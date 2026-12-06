#pragma once
// screens.hpp - boot, perfis e telas do shell (estilo console).

#include <string>
#include <vector>

#include "core/input.hpp"
#include "core/state.hpp"
#include "account/profiles.hpp"
#include "renderer.hpp"
#include "system/cpu.hpp"
#include "system/memory.hpp"
#include "ui.hpp"
#include "vkeyboard.hpp"
#include "widgets.hpp"

// App exibido na home. cover = tile, art = fundo grande. Qualquer um pode faltar.
struct AppEntry {
    std::string name;
    std::string description;
    std::string cover;
    std::string art;
    std::string exec;
    // Metadados extras lidos do app.ini (todos opcionais)
    std::string id;        // nome da pasta do app
    std::string version;
    std::string category;  // game, app, music, video, streaming, gallery...
};

struct ListItem {
    std::string label;
    std::string value;
};

class BootScreen {
public:
    void update(float dt);
    void draw(Renderer& r);
    void skip();
    bool done() const { return hold_ > 0.7f; }

private:
    float t_ = 0.f, prog_ = 0.f, hold_ = 0.f;
};

// Escolha e gerenciamento de perfis (criar, renomear, cor, excluir), persistente.
class ProfileScreen {
public:
    ProfileScreen();
    void reopen();  // volta para a escolha (trocar de perfil)
    void handle(InputAction a);
    void update(float dt);
    void draw(Renderer& r);
    bool keyboard_open() const { return kb_.active(); }
    bool chosen() const { return chosen_; }
    Profile take_chosen();

private:
    enum class Mode { Browse, Menu, ConfirmDelete };
    enum class KbPurpose { Add, Rename };

    int slot_count() const {
        const int n = static_cast<int>(store_.profiles.size());
        return n + (n < ProfileStore::kMax ? 1 : 0);
    }

    ProfileStore store_;
    std::vector<float> scales_;
    Mode mode_ = Mode::Browse;
    KbPurpose kb_purpose_ = KbPurpose::Add;
    int sel_ = 0;
    int menu_sel_ = 0;
    bool confirm_yes_ = false;
    bool chosen_ = false;
    VKeyboard kb_;
    float t_ = 0.f;
};

enum class HomeEvent {
    None, Launch, Hardware, Settings, Profiles, Shutdown,
    Games, Media, Applications, Downloads, Library, Store, Search, Notifications, Details
};

class ShellScreens {
public:
    void set_apps(const std::vector<AppEntry>* apps);
    HomeEvent home_handle(InputAction a);  // navegacao/selecao da home
    int selected_app() const { return home_sel_; }

    void update(float dt, int menu_index);
    void snap(int menu_index) { sel_anim_ = static_cast<float>(menu_index); }

    // with_art: desenha a arte do app selecionado como fundo (antes do blur)
    void background(Renderer& r, bool with_art);
    void header(Renderer& r, const Profile* p);
    void home(Renderer& r);
    void hardware(Renderer& r, const CpuStatus& cpu, const MemoryStatus& mem);
    void settings(Renderer& r, const StateManager& st, bool blur_on);
    void in_game(Renderer& r);
    void hud(Renderer& r, const CpuStatus& cpu, const MemoryStatus& mem);
    void fade_in(Renderer& r, float a);  // a: 0 = preto, 1 = tela

private:
    void list(Renderer& r, const std::string& title, const std::vector<ListItem>& items, float y,
              float w);
    void top_bar(Renderer& r);
    void draw_art(Renderer& r);
    std::string current_art() const;
    int app_count() const { return apps_ ? static_cast<int>(apps_->size()) : 0; }

    const std::vector<AppEntry>* apps_ = nullptr;
    int home_sel_ = 0;
    int bar_sel_ = 0;
    bool bar_focus_ = false;

    float t_ = 0.f;
    float sel_anim_ = 0.f;
    float pos_ = 0.f;         // posicao suavizada da fileira de tiles
    float info_a_ = 1.f;      // fade do titulo/descricao
    float tile_focus_ = 1.f;  // 1 = foco nos tiles, 0 = barra superior
    float art_fade_ = 1.f;
    std::string art_cur_, art_prev_;
};