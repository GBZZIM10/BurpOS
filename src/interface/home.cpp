#include "interface/home.hpp"

#include <algorithm>
#include <cmath>
#include <ctime>

#include "interface/widgets.hpp"
#include "services/language.hpp"

using namespace ui;

namespace {
const Color kWhite{240, 244, 255, 255};
const Color kGray{160, 170, 195, 255};
constexpr int kTopMax = 9;

std::string first_char(const std::string& s) {
    size_t n = s.empty() ? 0 : 1;
    while (n < s.size() && (static_cast<unsigned char>(s[n]) & 0xC0) == 0x80) ++n;
    return s.substr(0, n);
}
}  // namespace

const LibraryEntry* HomeScreen::selected() const {
    if (sel_ < 0 || sel_ >= static_cast<int>(list().size())) return nullptr;
    return &list()[sel_];
}

void HomeScreen::rebuild_shelves() {
    // Games: favoritos primeiro, depois jogados mais recentemente, depois o resto.
    std::vector<LibraryEntry> games = lib_.games();
    std::stable_sort(games.begin(), games.end(), [&](const LibraryEntry& a, const LibraryEntry& b) {
        const bool fa = stats_.favorite(a.app.id), fb = stats_.favorite(b.app.id);
        if (fa != fb) return fa;
        return stats_.last_played(a.app.id) > stats_.last_played(b.app.id);
    });
    shelf_[0] = std::move(games);
    shelf_[1] = media_.entries();  // midia: nunca inclui jogos nem aplicativos
}

void HomeScreen::refresh() {
    const std::string keep = selected() ? selected()->app.id : std::string{};
    lib_.reload();
    media_.reload();
    rebuild_shelves();
    sel_ = 0;
    for (size_t i = 0; i < list().size(); ++i)
        if (!keep.empty() && list()[i].app.id == keep) sel_ = static_cast<int>(i);
    sel_ = std::clamp(sel_, 0, std::max(0, static_cast<int>(list().size()) - 1));
    pos_ = static_cast<float>(sel_);
    confirm_ = false;
    menu_open_ = false;
    button_ = 0;
}

int HomeScreen::button_count() const { return selected() ? 3 : 0; }

void HomeScreen::update(float dt) {
    t_ += dt;
    pos_ += (sel_ - pos_) * (1.f - std::exp(-12.f * dt));
    msg_time_ = std::max(0.f, msg_time_ - dt);
    cc_anim_ += ((cc_open_ ? 1.f : 0.f) - cc_anim_) * (1.f - std::exp(-14.f * dt));
    if (std::fabs((cc_open_ ? 1.f : 0.f) - cc_anim_) < 0.003f) cc_anim_ = cc_open_ ? 1.f : 0.f;
    art_mix_ = std::min(1.f, art_mix_ + dt * 3.2f);

    const LibraryEntry* item = selected();
    const std::string art = !item ? std::string{} : (item->app.art.empty() ? item->app.cover : item->app.art);
    if (art != art_cur_) {
        art_prev_ = art_cur_;
        art_cur_ = art;
        art_mix_ = 0.f;
    }
}

void HomeScreen::open_menu() {
    const LibraryEntry* item = selected();
    if (!item) return;
    menu_items_ = {MenuItem::Play, MenuItem::Details, MenuItem::Favorite};
    if (!item->system) menu_items_.push_back(MenuItem::Uninstall);
    menu_sel_ = 0;
    menu_open_ = true;
}

HomeEvent HomeScreen::handle(InputAction a) {
    const LibraryEntry* item = selected();

    if (a == InputAction::GUIDE && !confirm_ && !menu_open_) {
        cc_open_ = !cc_open_;
        cc_sel_ = std::clamp(cc_sel_, 0, 5);
        return HomeEvent::None;
    }
    if (cc_open_) {
        if (a == InputAction::LEFT) cc_sel_ = std::max(0, cc_sel_ - 1);
        if (a == InputAction::RIGHT) cc_sel_ = std::min(5, cc_sel_ + 1);
        if (a == InputAction::BACK) cc_open_ = false;
        if (a == InputAction::CONFIRM) {
            cc_open_ = false;
            switch (cc_sel_) {
                case 0: return HomeEvent::Notifications;
                case 1: return HomeEvent::Downloads;
                case 2: return HomeEvent::Profiles;
                case 3: return HomeEvent::Settings;
                case 4: return HomeEvent::Hardware;
                default: return HomeEvent::Shutdown;
            }
        }
        return HomeEvent::None;
    }

    if (confirm_) {
        if (a == InputAction::LEFT || a == InputAction::RIGHT) yes_ = !yes_;
        if (a == InputAction::BACK) confirm_ = false;
        if (a == InputAction::CONFIRM) {
            if (yes_ && item) {
                std::string error;
                message(lib_.remove(*item, error) ? "Removido." : error);
                refresh();
                focus_ = Focus::Tiles;
            }
            confirm_ = false;
        }
        return HomeEvent::None;
    }

    if (menu_open_) {
        const int n = static_cast<int>(menu_items_.size());
        if (a == InputAction::UP) menu_sel_ = (menu_sel_ + n - 1) % n;
        if (a == InputAction::DOWN) menu_sel_ = (menu_sel_ + 1) % n;
        if (a == InputAction::BACK || a == InputAction::OPTIONS) menu_open_ = false;
        if (a == InputAction::CONFIRM && item) {
            menu_open_ = false;
            switch (menu_items_[static_cast<size_t>(menu_sel_)]) {
                case MenuItem::Play: return HomeEvent::Launch;
                case MenuItem::Details: return HomeEvent::Details;
                case MenuItem::Favorite: {
                    const bool now = stats_.toggle_favorite(item->app.id);
                    message(now ? "Favorito adicionado." : "Favorito removido.");
                    refresh();
                    break;
                }
                case MenuItem::Uninstall:
                    confirm_ = true;
                    yes_ = false;
                    break;
            }
        }
        return HomeEvent::None;
    }

    // Atalhos globais da home
    if (a == InputAction::L1 || a == InputAction::R1) {
        const int next = std::clamp(tab_ + (a == InputAction::R1 ? 1 : -1), 0, 1);
        if (next != tab_) {
            tab_ = next;
            sel_ = 0;
            pos_ = 0.f;
            button_ = 0;
            if (focus_ == Focus::Top) top_ = tab_;
        }
        return HomeEvent::None;
    }
    if (a == InputAction::TRIANGLE) return HomeEvent::Search;
    if (a == InputAction::SQUARE && item && focus_ != Focus::Top) {
        const bool now = stats_.toggle_favorite(item->app.id);
        message(now ? "Favorito adicionado." : "Favorito removido.");
        refresh();
        return HomeEvent::None;
    }
    if (a == InputAction::OPTIONS && item) {
        open_menu();
        return HomeEvent::None;
    }

    const int dir = a == InputAction::LEFT ? -1 : a == InputAction::RIGHT ? 1 : 0;

    if (focus_ == Focus::Top) {
        top_ = std::clamp(top_ + dir, 0, kTopMax);
        if (dir != 0 && top_ < 2 && top_ != tab_) {
            tab_ = top_;
            sel_ = 0;
            pos_ = 0.f;
            button_ = 0;
        }
        if (a == InputAction::DOWN) focus_ = Focus::Tiles;
        if (a == InputAction::CONFIRM) {
            switch (top_) {
                case 0: return HomeEvent::Games;
                case 1: return HomeEvent::Media;
                case 2: return HomeEvent::Library;
                case 3: return HomeEvent::Store;
                case 4: return HomeEvent::Applications;
                case 5: return HomeEvent::Downloads;
                case 6: return HomeEvent::Search;
                case 7: return HomeEvent::Notifications;
                case 8: return HomeEvent::Settings;
                case 9: return HomeEvent::Profiles;
                default: focus_ = Focus::Tiles; break;
            }
        }
    } else if (focus_ == Focus::Buttons) {
        button_ = std::clamp(button_ + dir, 0, std::max(0, button_count() - 1));
        if (a == InputAction::UP || a == InputAction::BACK) focus_ = Focus::Tiles;
        if (a == InputAction::CONFIRM && item) {
            if (button_ == 0) return HomeEvent::Launch;
            if (button_ == 1) return HomeEvent::Details;
            const bool now = stats_.toggle_favorite(item->app.id);
            message(now ? "Favorito adicionado." : "Favorito removido.");
            refresh();
        }
    } else {
        if (dir != 0) {
            sel_ = std::clamp(sel_ + dir, 0, std::max(0, static_cast<int>(list().size()) - 1));
            button_ = 0;
        }
        if (a == InputAction::UP) {
            focus_ = Focus::Top;
            top_ = tab_;
        }
        if (a == InputAction::DOWN && item) focus_ = Focus::Buttons;
        if (a == InputAction::CONFIRM && item) return HomeEvent::Launch;
    }
    return HomeEvent::None;
}

void HomeScreen::draw(Renderer& r) {
    const float w = r.width();
    const float h = r.height();
    const LibraryEntry* item = selected();
    const bool en = LanguageService::instance().get() == Language::English;

    // Arte de fundo do item selecionado, com transicao suave entre itens.
    auto art = [&](const std::string& path, float alpha) {
        if (path.empty() || alpha <= 0.f) return;
        if (const Image* img = r.load_image(path); img && img->tex)
            r.image(img, 0.f, 0.f, w, h, 0.f, alpha, 0.38f, true);
    };
    art(art_prev_, 1.f - art_mix_ * 0.0f);
    art(art_cur_, art_mix_);
    r.gradient(0.f, 0.f, w, h * 0.22f, Color{4, 6, 12, 150}, Color{4, 6, 12, 0});
    r.gradient(0.f, h * 0.45f, w, h * 0.55f, Color{4, 6, 12, 0}, Color{4, 6, 12, 215});
    r.capture_blur();

    // Barra superior: abas
    const char* tabs[] = {en ? "Games" : "Jogos", en ? "Media" : "Mídia", en ? "Library" : "Biblioteca",
                          en ? "Store" : "Loja", en ? "Apps" : "Aplicativos", en ? "Downloads" : "Downloads"};
    float tx = 82.f;
    for (int i = 0; i < 6; ++i) {
        const bool active = (i < 2 && tab_ == i) || (focus_ == Focus::Top && top_ == i);
        const float tw = r.text_width(tabs[i], 23.f, active);
        r.text(tabs[i], 23.f, active ? kWhite : Color{205, 212, 224, 190}, tx, 66.f, Anchor::ML, active);
        if (active) r.rrect(tx, 94.f, tw + 4.f, 3.f, 1.5f, Color{115, 185, 255, 245});
        tx += tw + 25.f;
    }
    const Color ic{224, 232, 244, 230};
    auto underline = [&](int idx, float cx) {
        if (focus_ == Focus::Top && top_ == idx) r.rrect(cx - 20.f, 101.f, 40.f, 3.f, 1.5f, kWhite);
    };
    const float search_x = w - 425.f, bell_x = w - 355.f, gear_x = w - 285.f, prof_x = w - 195.f;
    r.rrect_outline(search_x - 10.f, 56.f, 20.f, 20.f, 10.f, 2.4f, ic);
    r.ribbon({{search_x + 7.f, 73.f}, {search_x + 15.f, 81.f}}, 3.2f, ic);
    underline(6, search_x);
    r.rrect(bell_x - 9.f, 57.f, 18.f, 15.f, 8.f, ic);
    r.rrect(bell_x - 11.f, 71.f, 22.f, 3.f, 1.5f, ic);
    r.circle(bell_x, 78.f, 2.5f, ic);
    if (unread_ > 0) r.circle(bell_x + 9.f, 58.f, 5.f, Color{255, 90, 100, 255});
    underline(7, bell_x);
    r.circle(gear_x, 66.f, 14.f, ic);
    r.circle(gear_x, 66.f, 5.f, Color{44, 53, 67, 255});
    for (int i = 0; i < 8; ++i) {
        const float ang = static_cast<float>(i) * 0.785398f;
        r.circle(gear_x + std::cos(ang) * 17.f, 66.f + std::sin(ang) * 17.f, 3.f, ic);
    }
    underline(8, gear_x);
    r.circle(prof_x, 66.f, 23.f, uiw::avatar_color(avatar_));
    r.circle(prof_x, 66.f, 25.f, Color{225, 235, 250, 85});
    r.text(first_char(name_), 23.f, kWhite, prof_x, 66.f, Anchor::MC, true);
    underline(9, prof_x);

    const std::time_t now = std::time(nullptr);
    char clock[16]{};
    if (const std::tm* tm = std::localtime(&now)) std::strftime(clock, sizeof clock, "%H:%M", tm);
    r.text(clock, 25.f, kWhite, w - 72.f, 66.f, Anchor::MR);

    // Carrossel
    const float tile = std::clamp(h * 0.175f, 132.f, 166.f);
    const float gap = tile + 30.f;
    const float shelf_y = h * 0.285f;
    const float center_x = w * 0.5f;
    r.clip(42.f, shelf_y - 28.f, w - 84.f, tile + 82.f);
    for (int i = 0; i < static_cast<int>(list().size()); ++i) {
        const LibraryEntry& entry = list()[static_cast<size_t>(i)];
        const AppEntry& app = entry.app;
        const float distance = static_cast<float>(i) - pos_;
        const float x = center_x + distance * gap - tile * 0.5f;
        if (x > w + tile || x < -tile * 2.f) continue;
        const bool is_sel = i == sel_;
        const float prox = 1.f - std::min(1.f, std::fabs(distance));
        const float scale = 0.91f + 0.135f * prox;
        const float size = tile * scale;
        const float draw_x = x + (tile - size) * 0.5f;
        const float draw_y = shelf_y + (tile - size) * 0.5f;
        const Image* cover = app.cover.empty() ? nullptr : r.load_image(app.cover);

        if (is_sel) {
            r.glow(center_x + distance * gap, shelf_y + tile * 0.5f, tile * 0.78f, Color{70, 155, 255, 42});
            const bool hot = focus_ == Focus::Tiles;
            r.rrect_outline(draw_x - 10.f, draw_y - 10.f, size + 20.f, size + 20.f, 24.f, 1.6f,
                            Color{246, 249, 255, static_cast<uint8_t>(hot ? 70 : 28)});
            r.rrect_outline(draw_x - 5.f, draw_y - 5.f, size + 10.f, size + 10.f, 19.f, 3.4f,
                            hot ? Color{246, 249, 255, 255} : Color{220, 230, 245, 120});
        }
        if (cover && cover->tex) {
            r.image(cover, draw_x, draw_y, size, size, 0.f, is_sel ? 1.f : 0.88f, 0.f, true);
        } else {
            r.rrect(draw_x, draw_y, size, size, 16.f, Color{40, 52, 76, 255});
            r.text(app.name, 23.f, kWhite, draw_x + size * 0.5f, draw_y + size * 0.5f, Anchor::MC, true,
                   uiw::fit_scale(r, app.name, 23.f, true, size - 18.f));
        }
        if (stats_.favorite(app.id)) r.circle(draw_x + size - 14.f, draw_y + 14.f, 7.f, Color{255, 200, 80, 255});
        if (status_ && !status_(entry).empty())
            r.circle(draw_x + 14.f, draw_y + 14.f, 7.f, Color{90, 170, 255, 255});
        if (is_sel) {
            r.text(app.name, 20.f, kWhite, center_x + distance * gap, shelf_y + tile + 35.f, Anchor::MC, true,
                   uiw::fit_scale(r, app.name, 20.f, true, gap - 8.f));
        }
    }
    r.unclip();

    // Painel de detalhes
    if (item) {
        const float left = std::max(82.f, w * 0.075f);
        const float title_y = h * 0.645f;
        const float title_size = std::clamp(h * 0.075f, 48.f, 68.f);
        r.text(item->app.name, title_size, kWhite, left, title_y, Anchor::ML, true,
               uiw::fit_scale(r, item->app.name, title_size, true, w * 0.58f));

        // Linha de metadados: ultimo uso, tempo de jogo, versao, status
        std::string meta;
        if (tab_ == 0) {
            meta = PlayStats::format_last(stats_.last_played(item->app.id), en);
            if (stats_.playtime(item->app.id) > 60.0)
                meta += "   •   " + PlayStats::format_playtime(stats_.playtime(item->app.id), en);
        } else if (!item->app.category.empty()) {
            meta = item->app.category;
        }
        if (!item->app.version.empty()) meta += (meta.empty() ? "" : "   •   ") + std::string("v") + item->app.version;
        if (!meta.empty()) r.text(meta, 21.f, Color{200, 210, 228, 220}, left, title_y + 46.f, Anchor::ML);
        if (status_) {
            const std::string st = status_(*item);
            if (!st.empty())
                r.text(st, 21.f, Color{120, 190, 255, 255}, left + r.text_width(meta, 21.f) + 28.f,
                       title_y + 46.f, Anchor::ML, true);
        }

        const auto lines = uiw::wrap_text(r, item->app.description, 23.f, w * 0.52f, 2);
        for (size_t i = 0; i < lines.size(); ++i)
            r.text(lines[i], 23.f, Color{220, 228, 240, 225}, left,
                   title_y + 90.f + static_cast<float>(i) * 32.f, Anchor::ML);

        // Botoes: Jogar/Continuar, Detalhes, Favorito
        const bool fav = stats_.favorite(item->app.id);
        const bool played = stats_.last_played(item->app.id) != 0;
        const std::string labels[3] = {
            tab_ == 1 ? (en ? "Open" : "Abrir") : played ? (en ? "Resume" : "Continuar") : (en ? "Play" : "Jogar"),
            en ? "Details" : "Detalhes",
            fav ? (en ? "Favorited" : "Favorito") : (en ? "Favorite" : "Favoritar")};
        const float widths[3] = {190.f, 170.f, 170.f};
        const float by = h * 0.865f;
        float bx = left;
        for (int i = 0; i < 3; ++i) {
            const bool f = focus_ == Focus::Buttons && button_ == i;
            const bool filled = f || (i == 2 && fav);
            r.rrect(bx, by, widths[i], 54.f, 27.f,
                    f ? Color{238, 244, 252, 245} : (filled ? Color{255, 200, 80, 70} : Color{230, 238, 250, 38}));
            r.rrect_outline(bx, by, widths[i], 54.f, 27.f, 1.4f,
                            Color{235, 242, 252, static_cast<uint8_t>(f ? 245 : 105)});
            r.text(labels[i], 22.f, f ? Color{25, 34, 48, 255} : kWhite, bx + widths[i] * 0.5f, by + 27.f,
                   Anchor::MC, true);
            bx += widths[i] + 16.f;
        }
    } else {
        r.text(tab_ == 0 ? (en ? "No games or apps installed" : "Nenhum jogo ou aplicativo instalado")
                         : (en ? "No media shortcuts (add media/<id>/media.ini)"
                               : "Nenhum atalho de mídia (adicione media/<id>/media.ini)"),
               30.f, kWhite, w * 0.5f, h * 0.64f, Anchor::MC, true,
               uiw::fit_scale(r, "Nenhum atalho de mídia (adicione media/<id>/media.ini)", 30.f, true, w - 160.f));
    }

    // Dicas de botoes (estilo PS5)
    if (!menu_open_ && !confirm_ && cc_anim_ < 0.5f) {
        using uiw::Glyph;
        std::vector<uiw::HintItem> hs;
        hs.push_back({Glyph::Cross, tab_ == 1 ? (en ? "Open" : "Abrir") : (en ? "Play" : "Jogar")});
        if (item) hs.push_back({Glyph::Square, en ? "Favorite" : "Favoritar"});
        hs.push_back({Glyph::Triangle, en ? "Search" : "Buscar"});
        if (item) hs.push_back({Glyph::Options, en ? "Options" : "Opções"});
        hs.push_back({Glyph::Shoulder, en ? "Tabs  L1/R1" : "Abas  L1/R1"});
        hs.push_back({Glyph::Guide, en ? "Control Center" : "Central de Controle"});
        uiw::hints(r, hs);
    }

    if (cc_anim_ > 0.001f) draw_control_center(r, en);

    if (msg_time_ > 0.f) {
        r.glass(w * 0.5f - 250.f, h * 0.13f, 500.f, 58.f, 18.f, Color{22, 29, 42, 210}, 0.95f, true);
        r.text(msg_, 22.f, kWhite, w * 0.5f, h * 0.13f + 29.f, Anchor::MC, true);
    }

    // Menu de contexto (Options)
    if (menu_open_ && item) {
        r.rect(0.f, 0.f, w, h, Color{0, 0, 0, 120});
        const float mw = 360.f, ih = 58.f, mh = ih * static_cast<float>(menu_items_.size()) + 24.f;
        const float mx = w * 0.5f - mw * 0.5f, my = h * 0.5f - mh * 0.5f;
        r.shadow(mx, my, mw, mh, 22.f, 30.f, Color{0, 0, 0, 150}, 10.f);
        r.glass(mx, my, mw, mh, 22.f, Color{30, 38, 54, 235}, 1.f, true);
        const bool fav = stats_.favorite(item->app.id);
        for (size_t i = 0; i < menu_items_.size(); ++i) {
            std::string label;
            switch (menu_items_[i]) {
                case MenuItem::Play: label = en ? "Play" : "Jogar"; break;
                case MenuItem::Details: label = en ? "Details" : "Detalhes"; break;
                case MenuItem::Favorite:
                    label = fav ? (en ? "Remove favorite" : "Remover favorito") : (en ? "Add to favorites" : "Favoritar");
                    break;
                case MenuItem::Uninstall: label = en ? "Uninstall" : "Desinstalar"; break;
            }
            const float iy = my + 12.f + static_cast<float>(i) * ih;
            const bool f = static_cast<int>(i) == menu_sel_;
            if (f) r.rrect(mx + 10.f, iy, mw - 20.f, ih - 6.f, 16.f, Color{235, 242, 252, 235});
            r.text(label, 23.f, f ? Color{25, 34, 48, 255} : kWhite, mx + 34.f, iy + (ih - 6.f) * 0.5f,
                   Anchor::ML, f);
        }
    }

    if (confirm_) {
        r.rect(0.f, 0.f, w, h, Color{0, 0, 0, 175});
        const float box_w = 540.f, box_h = 220.f;
        r.glass(w * 0.5f - box_w * 0.5f, h * 0.5f - box_h * 0.5f, box_w, box_h, 24.f, Color{34, 42, 56, 245}, 1.f, true);
        r.text(en ? "Delete this item from disk?" : "Excluir este item do disco?", 28.f, kWhite, w * 0.5f,
               h * 0.5f - 42.f, Anchor::MC, true);
        for (int i = 0; i < 2; ++i) {
            const float bx = w * 0.5f - 155.f + i * 180.f;
            const bool sel = yes_ == (i == 1);
            r.rrect(bx, h * 0.5f + 24.f, 140.f, 52.f, 26.f, sel ? Color{230, 240, 252, 240} : Color{255, 255, 255, 24});
            r.text(i == 0 ? (en ? "No" : "Não") : (en ? "Yes" : "Sim"), 22.f,
                   sel ? Color{25, 34, 48, 255} : kWhite, bx + 70.f, h * 0.5f + 50.f, Anchor::MC, true);
        }
    }
}

// ------------------------------------------------------- Central de Controle ----

namespace {

void cc_icon(Renderer& r, int idx, float cx, float cy, Color c) {
    switch (idx) {
        case 0:  // sino
            r.rrect(cx - 13.f, cy - 17.f, 26.f, 24.f, 12.f, c);
            r.rrect(cx - 17.f, cy + 4.f, 34.f, 5.f, 2.5f, c);
            r.circle(cx, cy + 15.f, 4.f, c);
            break;
        case 1:  // downloads
            r.rrect(cx - 3.f, cy - 18.f, 6.f, 22.f, 3.f, c);
            r.ribbon({{cx - 13.f, cy - 2.f}, {cx, cy + 12.f}, {cx + 13.f, cy - 2.f}}, 6.f, c);
            r.rrect(cx - 17.f, cy + 17.f, 34.f, 5.f, 2.5f, c);
            break;
        case 2:  // perfil
            r.circle(cx, cy - 8.f, 9.f, c);
            r.rrect(cx - 17.f, cy + 5.f, 34.f, 18.f, 9.f, c);
            break;
        case 3:  // engrenagem
            r.circle(cx, cy, 14.f, c);
            for (int i = 0; i < 8; ++i) {
                const float a = static_cast<float>(i) * 0.785398f;
                r.circle(cx + std::cos(a) * 17.f, cy + std::sin(a) * 17.f, 4.f, c);
            }
            r.circle(cx, cy, 6.f, Color{30, 38, 56, 255});
            break;
        case 4:  // hardware / chip
            r.rrect(cx - 13.f, cy - 13.f, 26.f, 26.f, 5.f, c);
            r.rrect(cx - 6.f, cy - 6.f, 12.f, 12.f, 2.f, Color{30, 38, 56, 255});
            for (int i = -1; i <= 1; ++i) {
                r.rect(cx + static_cast<float>(i) * 9.f - 1.5f, cy - 20.f, 3.f, 7.f, c);
                r.rect(cx + static_cast<float>(i) * 9.f - 1.5f, cy + 13.f, 3.f, 7.f, c);
                r.rect(cx - 20.f, cy + static_cast<float>(i) * 9.f - 1.5f, 7.f, 3.f, c);
                r.rect(cx + 13.f, cy + static_cast<float>(i) * 9.f - 1.5f, 7.f, 3.f, c);
            }
            break;
        default:  // energia
            r.rrect_outline(cx - 15.f, cy - 12.f, 30.f, 30.f, 15.f, 4.f, c);
            r.rect(cx - 8.f, cy - 22.f, 16.f, 16.f, Color{30, 38, 56, 255});
            r.rrect(cx - 3.f, cy - 21.f, 6.f, 20.f, 3.f, c);
            break;
    }
}

}  // namespace

void HomeScreen::draw_control_center(Renderer& r, bool en) {
    const float w = r.width(), h = r.height();
    const float k = ease_out_cubic(cc_anim_);
    r.rect(0.f, 0.f, w, h, Color{0, 0, 0, static_cast<uint8_t>(130.f * k)});

    const float pw = 940.f, ph = 236.f;
    const float px = (w - pw) * 0.5f;
    const float py = h - ph - 70.f + (1.f - k) * 90.f;
    r.shadow(px, py, pw, ph, 30.f, 40.f, fade(Color{0, 0, 0, 255}, k), 12.f);
    r.glass(px, py, pw, ph, 30.f, Color{26, 38, 66, 225}, k, true);

    // cabecalho: perfil + hora
    r.circle(px + 52.f, py + 46.f, 22.f, fade(uiw::avatar_color(avatar_), k));
    r.text(first_char(name_), 22.f, fade(kWhite, k), px + 52.f, py + 46.f, Anchor::MC, true);
    r.text(name_, 22.f, fade(kWhite, k), px + 84.f, py + 46.f, Anchor::ML, true);
    const std::time_t now = std::time(nullptr);
    char clock[16]{};
    if (const std::tm* tm = std::localtime(&now)) std::strftime(clock, sizeof clock, "%H:%M", tm);
    r.text(clock, 22.f, fade(kGray, k), px + pw - 36.f, py + 46.f, Anchor::MR);

    const char* labels_en[] = {"Notifications", "Downloads", "Profile", "Settings", "Hardware", "Power"};
    const char* labels_pt[] = {"Notificações", "Downloads", "Perfil", "Configurações", "Hardware", "Energia"};
    const float step = 140.f;
    const float x0 = px + pw * 0.5f - step * 2.5f;
    for (int i = 0; i < 6; ++i) {
        const float cx = x0 + step * static_cast<float>(i);
        const float cy = py + 118.f;
        const bool sel = i == cc_sel_;
        const float rad = sel ? 38.f : 33.f;
        if (sel) {
            r.glow(cx, cy, 90.f, fade(Color{90, 160, 255, 60}, k));
            r.rrect_outline(cx - rad - 5.f, cy - rad - 5.f, (rad + 5.f) * 2.f, (rad + 5.f) * 2.f, rad + 5.f, 3.f,
                            fade(Color{246, 249, 255, 255}, k));
        }
        r.circle(cx, cy, rad, fade(sel ? Color{246, 249, 255, 255} : Color{255, 255, 255, 40}, k));
        cc_icon(r, i, cx, cy, fade(sel ? Color{25, 34, 52, 255} : Color{235, 242, 255, 255}, k));
        if (i == 0 && unread_ > 0) r.circle(cx + rad * 0.7f, cy - rad * 0.7f, 8.f, fade(Color{255, 90, 100, 255}, k));
        r.text(en ? labels_en[i] : labels_pt[i], 19.f, fade(sel ? kWhite : kGray, k), cx, cy + rad + 24.f, Anchor::MC, sel,
               uiw::fit_scale(r, en ? labels_en[i] : labels_pt[i], 19.f, sel, step - 12.f));
    }
}
