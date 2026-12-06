#pragma once
// hub.hpp - telas de sistema descritas em XML: Biblioteca, Loja (BTStore), Hub de
// Midia, Configuracoes, Detalhes, Busca e Notificacoes. O Hub apenas alimenta os
// datasets e executa os comandos (action/options/on_select) declarados nos layouts.

#include <future>
#include <string>
#include <vector>

#include "account/profiles.hpp"
#include "core/input.hpp"
#include "core/state.hpp"
#include "interface/renderer.hpp"
#include "interface/vkeyboard.hpp"
#include "interface/xml_screen.hpp"
#include "services/notifications.hpp"
#include "system/audio.hpp"
#include "system/library.hpp"
#include "system/media.hpp"
#include "system/playstats.hpp"
#include "system/store.hpp"

struct HubDeps {
    Renderer& renderer;
    StateManager& state;
    InputManager& input;
    Library& library;
    MediaManager& media;
    PlayStats& stats;
    StoreCatalog& store;
    NotificationManager& notes;
    AudioManager& audio;
};

class Hub {
public:
    enum class Screen { None, Library, Store, Media, Settings, Details, Search, Notifications, Browser, Games, Applications, Downloads };
    enum class Event { None, Home, Launch, Profiles, Hardware, Shutdown, Restart, Browse, Editor };

    explicit Hub(HubDeps deps);

    void open(Screen screen);
    void close();  // sai do Hub (botao Guide/Inicio) limpando a pilha de voltar
    void open_details(const LibraryEntry& entry);
    void set_profile(const Profile& p) { profile_ = p; apply_labels(); }

    Event handle(InputAction action);
    void update(float dt);
    void draw(Renderer& r);

    LibraryEntry take_launch() { return launch_; }
    std::string take_url() { return browse_url_; }  // apos Event::Browse
    Screen screen() const { return screen_; }
    bool keyboard_open() const { return kb_.active(); }
    // Verdadeiro quando a biblioteca mudou (instalacao/remocao) e a home deve recarregar.
    bool consume_library_changed() { const bool v = library_dirty_; library_dirty_ = false; return v; }

    // Modo desenvolvedor (habilita o Editor XML, se compilado). Persistido em settings.cfg.
    bool developer_mode() const { return developer_; }

    // Persistencia de preferencias (settings.cfg) aplicada ao iniciar o shell.
    void load_settings();

private:
    static constexpr int kScreens = 12;
    burpos::XmlScreen& cur() { return screens_[static_cast<int>(screen_)]; }
    burpos::layout::DataModel& model_of(Screen s) { return screens_[static_cast<int>(s)].model(); }

    Event dispatch(const std::string& cmd);
    Event settings_command(const std::string& id);
    Event go_back();
    void notify(const std::string& title, const std::string& body = {});

    void apply_labels();
    void save_settings() const;
    void rebuild_current();
    void sync_store();

    void build_library(const std::string& tab, Screen target = Screen::Library);
    void build_store(const std::string& tab);
    void build_media(const std::string& category);
    void build_settings(const std::string& category);
    void build_search();
    void build_notifications();
    void build_browser(const std::string& tab);
    Event start_browse(const std::string& url);
    void load_browser_data();
    void save_history() const;
    void show_details(const LibraryEntry& entry);

    burpos::layout::Fields entry_fields(const LibraryEntry& e, const std::string& cmd,
                                        const std::string& opt) const;
    const StoreItem* store_item(const std::string& id) const;
    bool english() const;
    std::string tr(const std::string& pt, const std::string& en) const { return english() ? en : pt; }

    HubDeps d_;
    burpos::XmlScreen screens_[kScreens];
    Screen screen_ = Screen::None;
    Screen previous_ = Screen::None;
    std::vector<Screen> history_;
    Profile profile_;
    VKeyboard kb_;
    LibraryEntry launch_, details_;
    bool details_valid_ = false;

    std::string tab_[kScreens];
    std::vector<LibraryEntry> lib_items_, search_items_, media_entries_;
    std::vector<MediaFile> media_files_;
    std::string query_;

    int net_state_ = 0;  // 0 desconhecido, 1 verificando, 2 online, 3 offline
    std::future<bool> net_future_;
    long long games_bytes_ = -1;
    float store_timer_ = 0.f;
    bool library_dirty_ = false;
    bool developer_ = false;

    // Navegador
    struct Bookmark { std::string title, url; };
    std::vector<Bookmark> bookmarks_;
    std::vector<std::string> browser_history_;
    std::vector<std::string> browser_urls_;  // URL de cada card exibido
    std::string browse_url_;
    bool kb_for_url_ = false;
};
