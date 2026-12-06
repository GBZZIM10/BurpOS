#pragma once

#include <functional>
#include <string>
#include <vector>

#include "core/input.hpp"
#include "interface/renderer.hpp"
#include "interface/screens.hpp"
#include "system/library.hpp"
#include "system/media.hpp"
#include "system/playstats.hpp"

// Tela inicial estilo console: abas (Games, Media, Library, Store), icones de
// sistema (busca, notificacoes, configuracoes, perfil) e carrossel de capas.
// Games = jogos + aplicativos instalados. Media = somente atalhos de midia
// (MediaManager); os dois conjuntos nunca se misturam.
class HomeScreen {
public:
    HomeScreen(Library& library, MediaManager& media, PlayStats& stats)
        : lib_(library), media_(media), stats_(stats) {}

    HomeEvent handle(InputAction a);
    void update(float dt);
    void draw(Renderer& r);
    void refresh();
    void set_profile(const std::string& name, int avatar) { name_ = name; avatar_ = avatar; }
    void set_unread(int n) { unread_ = n; }
    // Texto de status por item (ex.: "Atualizacao disponivel"); vazio = nenhum.
    void set_status_provider(std::function<std::string(const LibraryEntry&)> fn) { status_ = std::move(fn); }
    void message(const std::string& text) { msg_ = text; msg_time_ = 3.f; }
    const LibraryEntry* selected() const;

private:
    enum class Focus { Top, Buttons, Tiles };
    enum class MenuItem { Play, Details, Favorite, Uninstall };

    const std::vector<LibraryEntry>& list() const { return shelf_[tab_]; }
    void rebuild_shelves();
    void open_menu();
    int button_count() const;

    Library& lib_;
    MediaManager& media_;
    PlayStats& stats_;
    std::function<std::string(const LibraryEntry&)> status_;

    std::vector<LibraryEntry> shelf_[2];
    Focus focus_ = Focus::Tiles;
    int tab_ = 0;      // 0 = Games, 1 = Media
    int sel_ = 0;
    int top_ = 0;      // Games, Media, Library, Store, Apps, Downloads, Search, Notifications, Settings, Profile
    int button_ = 0;   // 0 jogar, 1 detalhes, 2 favorito

    // Central de Controle (botao Guide / F2 / Home): atalhos de sistema em folha inferior.
    bool cc_open_ = false;
    int cc_sel_ = 0;
    float cc_anim_ = 0.f;
    void draw_control_center(Renderer& r, bool en);

    bool menu_open_ = false;
    int menu_sel_ = 0;
    std::vector<MenuItem> menu_items_;
    bool confirm_ = false;
    bool yes_ = false;

    float pos_ = 0.f;
    float msg_time_ = 0.f;
    float t_ = 0.f;
    int unread_ = 0;
    std::string msg_;
    std::string name_;
    int avatar_ = 0;

    std::string art_cur_, art_prev_;
    float art_mix_ = 1.f;
};
