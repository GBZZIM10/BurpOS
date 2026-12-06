#include <algorithm>
#include <chrono>
#include <string>
#include <thread>
#include <vector>
#include <SDL2/SDL.h>

#include "core/input.hpp"
#include "core/paths.hpp"
#include "core/state.hpp"
#include "interface/home.hpp"
#include "interface/hub.hpp"
#include "interface/renderer.hpp"
#include "interface/screens.hpp"
#include "interface/theme/theme_manager.hpp"
#include "services/language.hpp"
#include "services/notifications.hpp"
#include "system/audio.hpp"
#include "system/browser.hpp"
#include "system/hotkey.hpp"
#include "system/cpu.hpp"
#include "system/library.hpp"
#include "system/media.hpp"
#include "system/memory.hpp"
#include "system/playstats.hpp"
#include "system/process.hpp"
#include "system/store.hpp"

#ifdef BURPOS_EDITOR
#include <cstdlib>
#include <cstring>

#include "dev/xml_editor.hpp"
#endif

enum class Phase { Boot, Profiles, Home, Hub, Hardware, InGame };

int main(int argc, char** argv) {
    (void)argc;
    (void)argv;
    #ifdef _WIN32
        SDL_SetMainReady();
    #endif

    // Botoes do controle continuam chegando com o navegador (outro app) em primeiro plano.
    SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS, "1");

    LanguageService::instance().load();

    Renderer renderer;
    if (!renderer.init()) return 1;

    // Tema global (cores $nome usadas pelos layouts XML em layouts/)
    if (!burpos::ThemeManager::instance().load("layouts/theme.xml"))
        SDL_Log("Tema layouts/theme.xml nao encontrado; usando cores padrao.");

    StateManager state;
    InputManager input;
    CpuMonitor cpu;
    MemoryMonitor memory;

    Library library(".");
    MediaManager media(".");
    PlayStats stats;
    StoreCatalog store(".");
    store.reload(library);
    NotificationManager notes;
    AudioManager audio;
    audio.init();

    HomeScreen home(library, media, stats);
    home.set_status_provider([&](const LibraryEntry& e) -> std::string {
        for (const auto& s : store.items())
            if (s.id == e.app.id && s.update)
                return LanguageService::instance().get() == Language::English ? "Update available"
                                                                             : "Atualização disponível";
        return {};
    });

    Hub hub(HubDeps{renderer, state, input, library, media, stats, store, notes, audio});

#ifdef BURPOS_EDITOR
    // Editor XML de desenvolvedor: so existe com modo desenvolvedor ligado
    // (Configuracoes > Sistema, --dev ou BURPOS_DEV=1) e nunca com --no-editor / BURPOS_NO_EDITOR=1.
    bool editor_forced_off = std::getenv("BURPOS_NO_EDITOR") != nullptr;
    bool editor_forced_on = std::getenv("BURPOS_DEV") != nullptr;
    for (int i = 1; i < argc; ++i) {
        if (std::strcmp(argv[i], "--no-editor") == 0) editor_forced_off = true;
        if (std::strcmp(argv[i], "--dev") == 0) editor_forced_on = true;
    }
    burpos::dev::XmlEditor editor(renderer);
    input.set_event_tap([&](const SDL_Event& e) { return editor.on_event(e); });
#endif

    GameProcess game;
    std::vector<AppEntry> running_apps;
    std::string running_id;
    std::chrono::steady_clock::time_point running_since{};
    bool running_browser = false;
    float exit_hold = 0.f;

    ShellScreens shell;
    BootScreen boot;
    ProfileScreen profiles;
    Profile current_profile;

    Phase phase = Phase::Boot;
    float fade = 0.f;
    audio.play("boot");

    std::this_thread::sleep_for(std::chrono::milliseconds(200));
    CpuStatus cpu_status = cpu.atualizar();
    MemoryStatus memory_status = memory.atualizar();

    state.configurar_menu(5);

    auto go = [&](Phase p) { phase = p; fade = 0.f; };

    auto launch = [&](const LibraryEntry& item) {
        // exec=burpos://browser (app.ini) abre o navegador embutido do BurpOS.
        if (item.app.exec.rfind("burpos://browser", 0) == 0) {
            hub.open(Hub::Screen::Browser);
            go(Phase::Hub);
            return;
        }
        if (game.start(item.app.exec, item.dir)) {
            stats.record_launch(item.app.id);
            running_id = item.app.id;
            running_since = std::chrono::steady_clock::now();
            running_apps = {item.app};
            shell.set_apps(&running_apps);
            go(Phase::InGame);
        } else {
            notes.push("Não foi possível abrir", "Confira exec no app.ini de " + item.app.name);
        }
    };

    auto open_browser = [&](const std::string& url) {
        burpos::browser::Launch cmd;
        std::string error;
        if (burpos::browser::build_launch(url, cmd, error) &&
            game.start(cmd.exec, burpos::data_dir(), cmd.args)) {
            running_id = "browser";
            running_since = std::chrono::steady_clock::now();
            running_browser = true;
            exit_hold = 0.f;
            AppEntry app;
            app.name = "Navegador";
            running_apps = {app};
            shell.set_apps(&running_apps);
            go(Phase::InGame);
        } else {
            notes.push("Navegador", error.empty() ? "Não foi possível abrir o navegador." : error);
            hub.open(Hub::Screen::Browser);
            go(Phase::Hub);
        }
    };

    auto hub_event = [&](Hub::Event ev) {
        switch (ev) {
            case Hub::Event::Home: home.refresh(); go(Phase::Home); break;
            case Hub::Event::Launch: launch(hub.take_launch()); break;
            case Hub::Event::Profiles: profiles.reopen(); go(Phase::Profiles); break;
            case Hub::Event::Hardware: go(Phase::Hardware); break;
            case Hub::Event::Shutdown: state.encerrar(); break;
            case Hub::Event::Restart: boot = BootScreen{}; audio.play("boot"); go(Phase::Boot); break;
            case Hub::Event::Browse: open_browser(hub.take_url()); break;
            case Hub::Event::Editor:
#ifdef BURPOS_EDITOR
                editor.toggle();
#endif
                break;
            case Hub::Event::None: break;
        }
    };

    auto last = std::chrono::steady_clock::now();

    while (state.esta_rodando()) {
        const auto frame_start = std::chrono::steady_clock::now();
        float dt = std::chrono::duration<float>(frame_start - last).count();
        last = frame_start;
        dt = std::clamp(dt, 0.f, 0.05f);

        if (state.deve_atualizar_hardware(1000)) {
            cpu_status = cpu.atualizar();
            memory_status = memory.atualizar();
        }

#ifdef BURPOS_EDITOR
        editor.set_enabled(!editor_forced_off && (editor_forced_on || hub.developer_mode()));
        editor.update(dt);
        if (const std::string em = editor.take_message(); !em.empty()) notes.push(em);
#endif

        const InputAction action = input.ler_acao();

        if (action == InputAction::QUIT && phase != Phase::InGame &&
            (phase != Phase::Profiles || !profiles.keyboard_open())) {
            state.encerrar();
        }

        switch (phase) {
            case Phase::Boot:
                if (action == InputAction::CONFIRM) boot.skip();
                boot.update(dt);
                if (boot.done()) {
                    profiles.reopen();
                    go(Phase::Profiles);
                }
                break;

            case Phase::Profiles:
                profiles.handle(action);
                profiles.update(dt);
                if (profiles.chosen()) {
                    current_profile = profiles.take_chosen();
                    home.set_profile(current_profile.name, current_profile.avatar);
                    hub.set_profile(current_profile);
                    home.refresh();
                    notes.push("Olá, " + current_profile.name);
                    go(Phase::Home);
                }
                break;

            case Phase::Home: {
                if (action == InputAction::TOGGLE_OVERLAY) {
                    state.alternar_overlay();
                    break;
                }
                switch (home.handle(action)) {
                    case HomeEvent::Launch:
                        if (const LibraryEntry* item = home.selected()) launch(*item);
                        break;
                    case HomeEvent::Details:
                        if (const LibraryEntry* item = home.selected()) {
                            hub.open_details(*item);
                            go(Phase::Hub);
                        }
                        break;
                    case HomeEvent::Games: hub.open(Hub::Screen::Games); go(Phase::Hub); break;
                    case HomeEvent::Media: hub.open(Hub::Screen::Media); go(Phase::Hub); break;
                    case HomeEvent::Applications: hub.open(Hub::Screen::Applications); go(Phase::Hub); break;
                    case HomeEvent::Downloads: hub.open(Hub::Screen::Downloads); go(Phase::Hub); break;
                    case HomeEvent::Library: hub.open(Hub::Screen::Library); go(Phase::Hub); break;
                    case HomeEvent::Store: hub.open(Hub::Screen::Store); go(Phase::Hub); break;
                    case HomeEvent::Search: hub.open(Hub::Screen::Search); go(Phase::Hub); break;
                    case HomeEvent::Notifications: hub.open(Hub::Screen::Notifications); go(Phase::Hub); break;
                    case HomeEvent::Settings: hub.open(Hub::Screen::Settings); go(Phase::Hub); break;
                    case HomeEvent::Hardware: go(Phase::Hardware); break;
                    case HomeEvent::Profiles: profiles.reopen(); go(Phase::Profiles); break;
                    case HomeEvent::Shutdown: state.encerrar(); break;
                    case HomeEvent::None: break;
                }
                break;
            }

            case Phase::Hub:
                if (action == InputAction::GUIDE && !hub.keyboard_open()) {
                    hub.close();
                    home.refresh();
                    go(Phase::Home);
                } else if (action == InputAction::TOGGLE_OVERLAY && !hub.keyboard_open()) state.alternar_overlay();
                else hub_event(hub.handle(action));
                break;

            case Phase::Hardware:
                if (action == InputAction::BACK) go(Phase::Home);
                else if (action == InputAction::TOGGLE_OVERLAY) state.alternar_overlay();
                break;

            case Phase::InGame:
                // Saida do navegador: Guide ou Select+Start (controle) / Ctrl+Alt+Backspace (Windows).
                if (running_browser && game.running()) {
                    const bool combo = input.exit_combo() || burpos::platform::exit_keys_down();
                    exit_hold = combo ? exit_hold + dt : 0.f;
                    if (exit_hold >= 0.5f) game.stop();
                }
                if (!game.running()) {
                    if (running_browser) {
                        running_browser = false;
                        hub.open(Hub::Screen::Browser);
                        go(Phase::Hub);
                        break;
                    }
                    stats.record_exit(running_id,
                        std::chrono::duration<double>(std::chrono::steady_clock::now() - running_since).count());
                    home.refresh();
                    go(Phase::Home);
                }
                break;
        }

        // Instalacoes da loja e downloads continuam em qualquer tela.
        hub.update(dt);
        if (hub.consume_library_changed() && phase == Phase::Home) home.refresh();
        notes.update(dt);
        home.set_unread(notes.unread());

        shell.update(dt, state.get_indice_menu());
        home.update(dt);
        fade = std::min(1.f, fade + dt * 3.f);

        renderer.begin_frame();

        switch (phase) {
            case Phase::Boot:
                boot.draw(renderer);
                break;
            case Phase::Profiles:
                shell.background(renderer, false);
                shell.header(renderer, nullptr);
                profiles.draw(renderer);
                break;
            case Phase::Home:
                shell.background(renderer, false);
                home.draw(renderer);
                break;
            case Phase::Hub:
                hub.draw(renderer);
                break;
            case Phase::Hardware:
                shell.background(renderer, false);
                shell.header(renderer, &current_profile);
                shell.hardware(renderer, cpu_status, memory_status);
                break;
            case Phase::InGame:
                shell.background(renderer, true);
                shell.header(renderer, &current_profile);
                shell.in_game(renderer);
                break;
        }
        if (state.is_overlay_ativo() && phase != Phase::Boot && phase != Phase::Profiles)
            shell.hud(renderer, cpu_status, memory_status);

        notes.draw(renderer);
        shell.fade_in(renderer, fade);
#ifdef BURPOS_EDITOR
        editor.draw();
#endif
        renderer.end_frame();

        const auto elapsed = std::chrono::steady_clock::now() - frame_start;
        if (elapsed < std::chrono::milliseconds(4))
            std::this_thread::sleep_for(std::chrono::milliseconds(4) - elapsed);
    }

    return 0;
}
