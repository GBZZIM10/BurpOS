#include "interface/hub.hpp"

#include <curl/curl.h>

#include <algorithm>
#include <cstdio>
#include <filesystem>
#include <fstream>

#include "core/paths.hpp"
#include "interface/widgets.hpp"
#include "services/language.hpp"
#include "system/browser.hpp"
#include "update/updater.hpp"

namespace fs = std::filesystem;
using burpos::layout::Fields;

namespace {

constexpr const char* kVersion = "1.0.0";

constexpr const char* kLayouts[] = {"", "layouts/library.xml", "layouts/store.xml", "layouts/media.xml",
                                    "layouts/settings.xml", "layouts/details.xml",
                                    "layouts/search.xml", "layouts/notifications.xml",
                                    "layouts/browser.xml", "layouts/games.xml",
                                    "layouts/applications.xml", "layouts/downloads.xml"};

struct Label { const char* key; const char* pt; const char* en; };
constexpr Label kLabels[] = {
    {"back", "Voltar", "Back"}, {"select", "Selecionar", "Select"}, {"options", "Opções", "Options"},
    {"library", "Biblioteca", "Library"}, {"store", "Loja", "Store"}, {"media", "Mídia", "Media"},
    {"settings", "Configurações", "Settings"}, {"search", "Pesquisar", "Search"},
    {"notifications", "Notificações", "Notifications"}, {"play", "Jogar", "Play"},
    {"favorite", "Favoritar", "Favorite"}, {"uninstall", "Desinstalar", "Uninstall"},
    {"yes", "Sim", "Yes"}, {"no", "Não", "No"}, {"tab_all", "Tudo", "All"},
    {"tab_games", "Jogos", "Games"}, {"tab_apps", "Aplicativos", "Apps"},
    {"tab_media", "Mídia", "Media"}, {"tab_downloads", "Downloads", "Downloads"},
    {"tab_recent", "Recentes", "Recent"}, {"tab_favorites", "Favoritos", "Favorites"},
    {"tab_updates", "Atualizações", "Updates"}, {"tab_music", "Música", "Music"},
    {"tab_video", "Vídeos", "Videos"}, {"tab_streaming", "Streaming", "Streaming"},
    {"tab_gallery", "Galeria", "Gallery"}, {"tab_screenshots", "Capturas", "Screenshots"},
    {"tab_recordings", "Gravações", "Recordings"}, {"cat_display", "Tela", "Display"},
    {"cat_audio", "Áudio", "Audio"}, {"cat_controller", "Controle", "Controllers"},
    {"cat_network", "Rede", "Network"}, {"cat_storage", "Armazenamento", "Storage"},
    {"cat_users", "Usuários", "Users"}, {"cat_notifications", "Notificações", "Notifications"},
    {"cat_system", "Sistema", "System"}, {"cat_power", "Energia", "Power"},
    {"lbl_version", "Versão", "Version"}, {"lbl_category", "Categoria", "Category"},
    {"lbl_last", "Último uso", "Last played"}, {"lbl_playtime", "Tempo de jogo", "Play time"},
    {"lbl_status", "Status", "Status"}, {"confirm_uninstall", "Desinstalar este item do disco?",
                                       "Remove this item from disk?"},
    {"clear", "Limpar tudo", "Clear all"}, {"browser", "Navegador", "Browser"},
    {"address", "Pesquisar ou digitar endereço", "Search or enter address"},
    {"tab_bookmarks", "Favoritos", "Bookmarks"},
    {"browser_exit", "Para sair do navegador: botão Guide ou Select+Start no controle  ·  Ctrl+Alt+Backspace (Windows)",
     "To leave the browser: Guide or Select+Start on the controller  ·  Ctrl+Alt+Backspace (Windows)"}, {"search_again", "Nova pesquisa", "New search"},
    {"empty", "Nada por aqui ainda.", "Nothing here yet."},
    {"hint_nav", "Setas/D-pad: navegar    Enter/X: selecionar    Esc/O: voltar    Tab/Options: opções    Q/E: abas",
     "Arrows/D-pad: move    Enter/X: select    Esc/O: back    Tab/Options: options    Q/E: tabs"},
};

std::string trim(const std::string& s) {
    const auto a = s.find_first_not_of(" \t\r\n");
    if (a == std::string::npos) return {};
    return s.substr(a, s.find_last_not_of(" \t\r\n") - a + 1);
}

std::string lower(std::string s) {
    std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return s;
}

std::string bytes_text(long long b) {
    char buf[32];
    const double gb = 1024.0 * 1024.0 * 1024.0, mb = 1024.0 * 1024.0;
    if (b >= static_cast<long long>(gb)) std::snprintf(buf, sizeof buf, "%.1f GB", b / gb);
    else if (b >= static_cast<long long>(mb)) std::snprintf(buf, sizeof buf, "%.1f MB", b / mb);
    else std::snprintf(buf, sizeof buf, "%lld KB", b / 1024);
    return buf;
}

long long dir_bytes(const fs::path& p, int limit = 20000) {
    long long total = 0;
    int seen = 0;
    std::error_code ec;
    for (fs::recursive_directory_iterator it(p, ec), end; !ec && it != end && seen < limit; it.increment(ec), ++seen) {
        std::error_code e2;
        if (it->is_regular_file(e2)) total += static_cast<long long>(it->file_size(e2));
    }
    return total;
}

bool probe_network() {
    CURL* c = curl_easy_init();
    if (!c) return false;
    curl_easy_setopt(c, CURLOPT_URL, "https://www.google.com/generate_204");
    curl_easy_setopt(c, CURLOPT_NOBODY, 1L);
    curl_easy_setopt(c, CURLOPT_TIMEOUT, 3L);
    curl_easy_setopt(c, CURLOPT_CONNECTTIMEOUT, 3L);
    const bool ok = curl_easy_perform(c) == CURLE_OK;
    curl_easy_cleanup(c);
    return ok;
}

std::string on_off(bool v, bool en) { return v ? (en ? "On" : "Ligado") : (en ? "Off" : "Desligado"); }

// "cmd:arg" -> {cmd, arg}
std::pair<std::string, std::string> split_cmd(const std::string& c) {
    const auto p = c.find(':');
    return p == std::string::npos ? std::pair{c, std::string{}} : std::pair{c.substr(0, p), c.substr(p + 1)};
}

}  // namespace

Hub::Hub(HubDeps deps) : d_(deps) {
    static bool curl_ready = (curl_global_init(CURL_GLOBAL_DEFAULT), true);
    (void)curl_ready;
    for (int i = 1; i < kScreens; ++i) screens_[i].load(kLayouts[i]);
    load_settings();
    load_browser_data();
    apply_labels();
}

bool Hub::english() const { return LanguageService::instance().get() == Language::English; }

// ------------------------------------------------------------ preferencias ----

void Hub::load_settings() {
    std::ifstream in(burpos::data_dir() + "/settings.cfg");
    std::string line;
    while (in && std::getline(in, line)) {
        const auto eq = line.find('=');
        if (eq == std::string::npos) continue;
        const std::string k = trim(line.substr(0, eq)), v = trim(line.substr(eq + 1));
        if (k == "blur") d_.renderer.set_blur_enabled(v == "1");
        else if (k == "overlay") { if ((v == "1") != d_.state.is_overlay_ativo()) d_.state.alternar_overlay(); }
        else if (k == "volume") d_.audio.set_volume(std::atoi(v.c_str()));
        else if (k == "ui_sounds") d_.audio.set_ui_sounds(v == "1");
        else if (k == "deadzone") d_.input.set_deadzone(static_cast<float>(std::atof(v.c_str())));
        else if (k == "toasts") d_.notes.set_toasts_enabled(v == "1");
        else if (k == "developer") developer_ = v == "1";
    }
}

void Hub::save_settings() const {
    std::ofstream out(burpos::data_file("settings.cfg"), std::ios::trunc);
    out << "blur=" << d_.renderer.blur_enabled() << "\noverlay=" << d_.state.is_overlay_ativo()
        << "\nvolume=" << d_.audio.volume() << "\nui_sounds=" << d_.audio.ui_sounds()
        << "\ndeadzone=" << d_.input.deadzone() << "\ntoasts=" << d_.notes.toasts_enabled()
        << "\ndeveloper=" << developer_ << "\n";
}

void Hub::apply_labels() {
    const bool en = english();
    for (auto& s : screens_) {
        for (const auto& l : kLabels) s.model().set_var(std::string("t.") + l.key, en ? l.en : l.pt);
        s.model().set_var("user.name", profile_.name);
        s.model().set_var("user.initial", profile_.name.empty() ? "?" : profile_.name.substr(0, 1));
        s.model().set_var("version", kVersion);
    }
}

// ------------------------------------------------------------------ dados ----

const StoreItem* Hub::store_item(const std::string& id) const {
    for (const auto& s : d_.store.items())
        if (s.id == id) return &s;
    return nullptr;
}

Fields Hub::entry_fields(const LibraryEntry& e, const std::string& cmd, const std::string& opt) const {
    const bool en = english();
    Fields f;
    f["id"] = e.app.id;
    f["title"] = e.app.name;
    f["desc"] = e.app.description;
    f["cover"] = e.app.cover;
    f["art"] = e.app.art.empty() ? e.app.cover : e.app.art;
    f["cmd"] = cmd;
    f["opt"] = opt;
    f["initial"] = e.app.name.empty() ? "?" : e.app.name.substr(0, 1);
    const bool fav = d_.stats.favorite(e.app.id);
    f["fav"] = fav ? "1" : "";
    std::string sub = e.app.category.empty() ? (e.system ? tr("Aplicativo", "App") : tr("Jogo", "Game")) : e.app.category;
    if (!e.app.version.empty()) sub += "  ·  v" + e.app.version;
    f["subtitle"] = sub;
    const StoreItem* si = store_item(e.app.id);
    f["status"] = (si && si->update) ? tr("Atualização disponível", "Update available")
                                   : (fav ? (en ? "Favorite" : "Favorito") : "");
    return f;
}

void Hub::build_library(const std::string& tab, Screen target) {
    tab_[static_cast<int>(target)] = tab;
    lib_items_.clear();
    auto add = [&](const std::vector<LibraryEntry>& v) { lib_items_.insert(lib_items_.end(), v.begin(), v.end()); };
    auto recent_or_favorites = [&]() {
        if (tab == "recent") {
            lib_items_.erase(std::remove_if(lib_items_.begin(), lib_items_.end(),
                [&](const LibraryEntry& e) { return d_.stats.last_played(e.app.id) == 0; }), lib_items_.end());
            std::sort(lib_items_.begin(), lib_items_.end(), [&](const LibraryEntry& a, const LibraryEntry& b) {
                return d_.stats.last_played(a.app.id) > d_.stats.last_played(b.app.id);
            });
        } else if (tab == "favorites") {
            lib_items_.erase(std::remove_if(lib_items_.begin(), lib_items_.end(),
                [&](const LibraryEntry& e) { return !d_.stats.favorite(e.app.id); }), lib_items_.end());
        }
    };

    if (target == Screen::Games) {
        add(d_.library.games());
        recent_or_favorites();
    } else if (target == Screen::Applications) {
        add(d_.library.apps());
    } else if (target == Screen::Downloads || tab == "downloads") {
        for (const auto& g : d_.library.games())
            if (store_item(g.app.id)) lib_items_.push_back(g);
    } else if (tab == "games") add(d_.library.games());
    else if (tab == "apps") add(d_.library.apps());
    else if (tab == "media") add(d_.media.entries());
    else {
        add(d_.library.games());
        add(d_.library.apps());
        add(d_.media.entries());
        recent_or_favorites();
    }

    std::vector<Fields> rows;
    for (size_t i = 0; i < lib_items_.size(); ++i)
        rows.push_back(entry_fields(lib_items_[i], "open:" + std::to_string(i), "fav:" + std::to_string(i)));
    auto& m = model_of(target);
    m.set_rows("library.items", std::move(rows));
    m.set_var("library.empty", lib_items_.empty() ? "1" : "");
    m.set_var("library.count", std::to_string(lib_items_.size()));
    screens_[static_cast<int>(target)].refresh();
}

void Hub::build_store(const std::string& tab) {
    tab_[static_cast<int>(Screen::Store)] = tab;
    const bool en = english();
    std::vector<Fields> rows;
    for (const auto& s : d_.store.items()) {
        if (tab == "games" && s.category != "game") continue;
        if (tab == "apps" && s.category != "app") continue;
        if (tab == "updates" && !s.update) continue;
        Fields f;
        f["id"] = s.id;
        f["title"] = s.name;
        f["desc"] = s.description;
        f["cover"] = s.cover;
        f["art"] = s.art.empty() ? s.cover : s.art;
        f["initial"] = s.name.empty() ? "?" : s.name.substr(0, 1);
        f["subtitle"] = bytes_text(s.size) + (s.version.empty() ? "" : "  ·  v" + s.version);
        const bool installing = d_.store.busy() && d_.store.current_id() == s.id;
        if (installing) {
            char b[32];
            std::snprintf(b, sizeof b, en ? "Downloading %d%%" : "Baixando %d%%",
                          static_cast<int>(d_.store.progress() * 100.f));
            f["status"] = b;
            f["progress"] = std::to_string(d_.store.progress());
        } else if (s.update) f["status"] = en ? "Update" : "Atualizar";
        else if (s.installed) f["status"] = en ? "Installed" : "Instalado";
        else f["status"] = en ? "Get" : "Obter";
        f["installed"] = s.installed && !s.update ? "1" : "";
        f["cmd"] = "store:" + s.id;
        f["opt"] = s.installed ? "storeinfo:" + s.id : "";
        rows.push_back(std::move(f));
    }
    auto& m = model_of(Screen::Store);
    m.set_rows("store.items", std::move(rows));
    m.set_var("store.empty", m.count("store.items") == 0 ? "1" : "");
    screens_[static_cast<int>(Screen::Store)].refresh();
}

void Hub::build_media(const std::string& category) {
    tab_[static_cast<int>(Screen::Media)] = category;
    media_entries_.clear();
    media_files_.clear();
    std::vector<Fields> rows;
    for (const auto& e : d_.media.entries()) {
        if (e.app.category != category) continue;
        Fields f = entry_fields(e, "mlaunch:" + std::to_string(media_entries_.size()), "");
        media_entries_.push_back(e);
        f["kind"] = "app";
        rows.push_back(std::move(f));
    }
    for (const auto& file : d_.media.files()) {
        if (file.category != category) continue;
        Fields f;
        f["title"] = file.title;
        f["cover"] = file.is_image ? file.path : "";
        f["art"] = file.is_image ? file.path : "";
        f["initial"] = file.title.empty() ? "?" : file.title.substr(0, 1);
        f["subtitle"] = fs::path(file.path).extension().string();
        f["cmd"] = "mfile:" + std::to_string(media_files_.size());
        f["kind"] = "file";
        media_files_.push_back(file);
        rows.push_back(std::move(f));
    }
    auto& m = model_of(Screen::Media);
    m.set_rows("media.items", std::move(rows));
    m.set_var("media.empty", m.count("media.items") == 0 ? "1" : "");
    screens_[static_cast<int>(Screen::Media)].refresh();
}

void Hub::build_settings(const std::string& cat) {
    tab_[static_cast<int>(Screen::Settings)] = cat;
    const bool en = english();
    std::vector<Fields> rows;
    auto add = [&](const std::string& id, const std::string& label, const std::string& value, bool action = true) {
        Fields f;
        f["id"] = id;
        f["label"] = label;
        f["value"] = value;
        f["cmd"] = action ? "set:" + id : "";
        rows.push_back(std::move(f));
    };

    if (cat == "display") {
        add("blur", tr("Efeitos de desfoque", "Blur effects"), on_off(d_.renderer.blur_enabled(), en));
        add("overlay", tr("Overlay de desempenho", "Performance overlay"), on_off(d_.state.is_overlay_ativo(), en));
        add("hardware", tr("Monitor de hardware", "Hardware monitor"), ">");
    } else if (cat == "audio") {
        add("volume", tr("Volume geral", "Master volume"), std::to_string(d_.audio.volume()) + "%");
        add("ui_sounds", tr("Sons da interface", "Interface sounds"), on_off(d_.audio.ui_sounds(), en));
        add("audio_state", tr("Dispositivo de áudio", "Audio device"),
            d_.audio.ready() ? tr("Pronto", "Ready") : tr("Indisponível", "Unavailable"), false);
    } else if (cat == "controller") {
        const std::string name = d_.input.controller_name();
        add("pad", tr("Controle conectado", "Connected controller"), name.empty() ? tr("Nenhum", "None") : name, false);
        char dz[16];
        std::snprintf(dz, sizeof dz, "%.0f%%", d_.input.deadzone() * 100.f);
        add("deadzone", tr("Zona morta do analógico", "Stick dead zone"), dz);
        add("mapfile", tr("Mapeamento de teclas", "Key mapping"), burpos::data_dir() + "/input.cfg", false);
    } else if (cat == "network") {
        const char* st[] = {"?", "...", "Online", "Offline"};
        add("net", tr("Estado da conexão", "Connection status"), st[net_state_], false);
        add("net_check", tr("Testar conexão", "Test connection"), ">");
    } else if (cat == "storage") {
        std::error_code ec;
        const auto sp = fs::space(".", ec);
        if (!ec) {
            add("disk_free", tr("Espaço livre", "Free space"), bytes_text(static_cast<long long>(sp.available)), false);
            add("disk_total", tr("Espaço total", "Total space"), bytes_text(static_cast<long long>(sp.capacity)), false);
        }
        if (games_bytes_ < 0) games_bytes_ = dir_bytes(fs::path("common") / "games");
        add("games_size", tr("Jogos instalados", "Installed games"),
            bytes_text(games_bytes_) + "  (" + std::to_string(d_.library.games().size()) + ")", false);
        add("storage_refresh", tr("Recalcular", "Recalculate"), ">");
    } else if (cat == "users") {
        add("user", tr("Usuário atual", "Current user"), profile_.name, false);
        add("switch_user", tr("Trocar / gerenciar perfis", "Switch / manage profiles"), ">");
    } else if (cat == "notifications") {
        add("toasts", tr("Avisos na tela", "On-screen toasts"), on_off(d_.notes.toasts_enabled(), en));
        add("clear_notes", tr("Limpar histórico", "Clear history"), std::to_string(d_.notes.history().size()));
    } else if (cat == "system") {
        add("language", tr("Idioma", "Language"), en ? "English" : "Português (BR)");
        add("updates", tr("Atualizações do sistema", "System updates"), ">");
#ifdef BURPOS_EDITOR
        add("developer", tr("Modo desenvolvedor", "Developer mode"), on_off(developer_, en));
        if (developer_) add("editor_open", tr("Editor XML (F12)", "XML editor (F12)"), ">");
#endif
        add("about", "BurpOS", std::string("v") + kVersion, false);
    } else if (cat == "power") {
        add("restart", tr("Reiniciar o shell", "Restart shell"), ">");
        add("shutdown", tr("Encerrar o BurpOS", "Shut down BurpOS"), ">");
    }
    static const char* kCats[] = {"display", "audio", "controller", "network", "storage",
                                  "users", "notifications", "system", "power"};
    std::vector<Fields> cats;
    for (const char* c : kCats) {
        std::string label = c;
        for (const auto& l : kLabels)
            if (std::string(l.key) == std::string("cat_") + c) label = en ? l.en : l.pt;
        cats.push_back({{"id", c}, {"label", label}});
    }
    model_of(Screen::Settings).set_rows("settings.cats", std::move(cats));
    model_of(Screen::Settings).set_rows("settings.rows", std::move(rows));
    screens_[static_cast<int>(Screen::Settings)].refresh();
}

void Hub::build_search() {
    search_items_.clear();
    std::vector<Fields> rows;
    const std::string q = lower(query_);
    auto match = [&](const std::string& name) { return !q.empty() && lower(name).find(q) != std::string::npos; };
    for (const auto* list : {&d_.library.games(), &d_.library.apps(), &d_.media.entries()}) {
        for (const auto& e : *list) {
            if (!match(e.app.name)) continue;
            rows.push_back(entry_fields(e, "sopen:" + std::to_string(search_items_.size()), ""));
            search_items_.push_back(e);
        }
    }
    for (const auto& s : d_.store.items()) {
        if (s.installed || !match(s.name)) continue;
        Fields f;
        f["title"] = s.name;
        f["subtitle"] = tr("Disponível na loja", "Available in the store");
        f["cover"] = s.cover;
        f["initial"] = s.name.substr(0, 1);
        f["cmd"] = "store:" + s.id;
        rows.push_back(std::move(f));
    }
    auto& m = model_of(Screen::Search);
    m.set_var("q", query_);
    m.set_var("search.empty", rows.empty() ? "1" : "");
    m.set_rows("search.items", std::move(rows));
    screens_[static_cast<int>(Screen::Search)].refresh();
}

void Hub::build_notifications() {
    std::vector<Fields> rows;
    for (const auto& n : d_.notes.history()) {
        char t[16]{};
        if (const std::tm* tm = std::localtime(&n.when)) std::strftime(t, sizeof t, "%d/%m %H:%M", tm);
        rows.push_back({{"title", n.title}, {"body", n.body}, {"time", t}, {"cmd", ""}});
    }
    auto& m = model_of(Screen::Notifications);
    m.set_var("notes.empty", rows.empty() ? "1" : "");
    m.set_rows("notes.items", std::move(rows));
    screens_[static_cast<int>(Screen::Notifications)].refresh();
}

void Hub::show_details(const LibraryEntry& e) {
    details_ = e;
    details_valid_ = true;
    const bool en = english();
    auto& m = model_of(Screen::Details);
    const bool fav = d_.stats.favorite(e.app.id);
    const StoreItem* si = store_item(e.app.id);
    m.set_var("d.title", e.app.name);
    m.set_var("d.desc", e.app.description.empty() ? tr("Sem descrição.", "No description.") : e.app.description);
    m.set_var("d.cover", e.app.cover);
    m.set_var("d.art", e.app.art.empty() ? e.app.cover : e.app.art);
    m.set_var("d.version", e.app.version.empty() ? "-" : e.app.version);
    m.set_var("d.category", e.app.category.empty() ? (e.system ? tr("Aplicativo", "App") : tr("Jogo", "Game")) : e.app.category);
    m.set_var("d.last", PlayStats::format_last(d_.stats.last_played(e.app.id), en));
    m.set_var("d.playtime", PlayStats::format_playtime(d_.stats.playtime(e.app.id), en));
    m.set_var("d.status", (si && si->update) ? tr("Atualização disponível", "Update available") : tr("Instalado", "Installed"));
    m.set_var("d.fav_label", fav ? tr("Remover dos favoritos", "Unfavorite") : tr("Favoritar", "Favorite"));
    m.set_var("d.can_uninstall", e.system ? "" : "1");
    m.set_var("d.confirm", "");
    screens_[static_cast<int>(Screen::Details)].refresh();
}

void Hub::rebuild_current() {
    const std::string& t = tab_[static_cast<int>(screen_)];
    switch (screen_) {
        case Screen::Library: build_library(t, Screen::Library); break;
        case Screen::Games: build_library(t.empty() ? "games" : t, Screen::Games); break;
        case Screen::Applications: build_library(t.empty() ? "apps" : t, Screen::Applications); break;
        case Screen::Downloads: build_library("downloads", Screen::Downloads); break;
        case Screen::Store: build_store(t); break;
        case Screen::Media: build_media(t); break;
        case Screen::Settings: build_settings(t); break;
        case Screen::Search: build_search(); break;
        case Screen::Notifications: build_notifications(); break;
        case Screen::Browser: build_browser(t); break;
        case Screen::Details: if (details_valid_) show_details(details_); break;
        default: break;
    }
}

void Hub::sync_store() {
    d_.library.reload();
    d_.media.reload();
    d_.store.reload(d_.library);
}

// ------------------------------------------------------------- navegacao ----

void Hub::notify(const std::string& title, const std::string& body) {
    d_.notes.push(title, body);
    d_.audio.play("notify");
}

void Hub::open(Screen s) {
    if (screen_ != Screen::None && screen_ != s) history_.push_back(screen_);
    screen_ = s;
    previous_ = Screen::None;
    sync_store();
    std::string& tab = tab_[static_cast<int>(s)];
    if (tab.empty()) {
        if (s == Screen::Media) tab = "music";
        else if (s == Screen::Settings) tab = "display";
        else if (s == Screen::Games) tab = "games";
        else if (s == Screen::Applications) tab = "apps";
        else if (s == Screen::Downloads) tab = "downloads";
        else tab = "all";
    }
    auto& m = cur().model();
    m.set_var("viewer", "");

    switch (s) {
        case Screen::Search:
            query_.clear();
            build_search();
            kb_for_url_ = false;
            kb_.open(tr("Pesquisar", "Search"), "", 24);
            break;
        case Screen::Settings: {
            games_bytes_ = -1;
            build_settings(tab);
            const char* order[] = {"display", "audio", "controller", "network", "storage",
                                   "users", "notifications", "system", "power"};
            for (int i = 0; i < 9; ++i)
                if (tab == order[i]) cur().select("settings.cats", i);
            cur().focus("settings.cats");
            break;
        }
        case Screen::Notifications:
            build_notifications();
            d_.notes.mark_all_read();
            cur().focus("notes.items");
            break;
        case Screen::Library: build_library(tab, Screen::Library); cur().focus("library.items"); break;
        case Screen::Games: build_library(tab.empty() ? "games" : tab, Screen::Games); cur().focus("library.items"); break;
        case Screen::Applications: build_library(tab.empty() ? "apps" : tab, Screen::Applications); cur().focus("library.items"); break;
        case Screen::Downloads: build_library("downloads", Screen::Downloads); cur().focus("library.items"); break;
        case Screen::Store: build_store(tab); cur().focus("store.items"); break;
        case Screen::Media: build_media(tab); cur().focus("media.items"); break;
        case Screen::Browser:
            if (tab == "all") tab = "bookmarks";
            build_browser(tab);
            cur().focus("addr_btn");
            break;
        default: break;
    }
}

void Hub::open_details(const LibraryEntry& entry) {
    if (screen_ != Screen::Details && screen_ != Screen::None) history_.push_back(screen_);
    if (screen_ != Screen::Details) previous_ = screen_ == Screen::None ? Screen::None : screen_;
    screen_ = Screen::Details;
    show_details(entry);
    cur().focus("details_actions");
}

Hub::Event Hub::go_back() {
    auto& m = cur().model();
    if (screen_ == Screen::Details && !m.var("d.confirm").empty()) {
        m.set_var("d.confirm", "");
        cur().refresh();
        cur().focus("details_actions");
        return Event::None;
    }
    if (screen_ == Screen::Media && !m.var("viewer").empty()) {
        m.set_var("viewer", "");
        return Event::None;
    }
    if (!history_.empty()) {
        screen_ = history_.back();
        history_.pop_back();
        previous_ = Screen::None;
        rebuild_current();
        return Event::None;
    }
    if (screen_ == Screen::Details && previous_ != Screen::None) {
        screen_ = previous_;
        previous_ = Screen::None;
        rebuild_current();
        return Event::None;
    }
    screen_ = Screen::None;
    return Event::Home;
}

Hub::Event Hub::settings_command(const std::string& id) {
    if (id == "blur") d_.renderer.set_blur_enabled(!d_.renderer.blur_enabled());
    else if (id == "overlay") d_.state.alternar_overlay();
    else if (id == "volume") d_.audio.set_volume(d_.audio.volume() >= 100 ? 0 : d_.audio.volume() + 10);
    else if (id == "ui_sounds") d_.audio.set_ui_sounds(!d_.audio.ui_sounds());
    else if (id == "deadzone") d_.input.set_deadzone(d_.input.deadzone() >= 0.79f ? 0.3f : d_.input.deadzone() + 0.1f);
    else if (id == "toasts") d_.notes.set_toasts_enabled(!d_.notes.toasts_enabled());
    else if (id == "developer") developer_ = !developer_;
    else if (id == "editor_open") return Event::Editor;
    else if (id == "clear_notes") d_.notes.clear();
    else if (id == "storage_refresh") games_bytes_ = -1;
    else if (id == "net_check") {
        net_state_ = 1;
        net_future_ = std::async(std::launch::async, probe_network);
    } else if (id == "language") {
        auto& lang = LanguageService::instance();
        lang.set(lang.get() == Language::PortugueseBR ? Language::English : Language::PortugueseBR);
        apply_labels();
    } else if (id == "updates") {
        UpdateService svc;
        UpdateInfo info = svc.check(kVersion);
        if (info.state == UpdateState::Available) {
            notify(tr("Atualização encontrada", "Update found"), info.message);
            info = svc.download();
        }
        notify(tr("Atualização do sistema", "System update"),
               info.state == UpdateState::Ready ? info.message
               : info.state == UpdateState::Failed ? info.message
               : info.state == UpdateState::NoUpdate ? tr("O sistema já está atualizado.", "System is up to date.")
               : info.message);
    } else if (id == "hardware") return Event::Hardware;
    else if (id == "switch_user") return Event::Profiles;
    else if (id == "restart") return Event::Restart;
    else if (id == "shutdown") return Event::Shutdown;

    save_settings();
    build_settings(tab_[static_cast<int>(Screen::Settings)]);
    return Event::None;
}

Hub::Event Hub::dispatch(const std::string& cmd) {
    if (cmd.empty()) return Event::None;
    const auto [name, arg] = split_cmd(cmd);
    auto idx_of = [&](size_t size) -> int {
        const int i = std::atoi(arg.c_str());
        return i >= 0 && static_cast<size_t>(i) < size ? i : -1;
    };

    if (name == "back") return go_back();

    if (name == "goto") {
        if (arg == "home") { screen_ = Screen::None; history_.clear(); return Event::Home; }
        static const std::pair<const char*, Screen> targets[] = {
            {"library", Screen::Library}, {"games", Screen::Games}, {"applications", Screen::Applications},
            {"downloads", Screen::Downloads}, {"store", Screen::Store}, {"media", Screen::Media},
            {"settings", Screen::Settings}, {"search", Screen::Search},
            {"notifications", Screen::Notifications}, {"browser", Screen::Browser}};
        for (const auto& [n, s] : targets)
            if (arg == n) open(s);
        return Event::None;
    }

    if (name == "tab") {
        switch (screen_) {
            case Screen::Library: build_library(arg, Screen::Library); cur().select("library.items", 0); break;
            case Screen::Games: build_library(arg == "all" ? "games" : arg, Screen::Games); cur().select("library.items", 0); break;
            case Screen::Applications: build_library("apps", Screen::Applications); cur().select("library.items", 0); break;
            case Screen::Downloads: build_library("downloads", Screen::Downloads); cur().select("library.items", 0); break;
            case Screen::Store: build_store(arg); cur().select("store.items", 0); break;
            case Screen::Media: build_media(arg); cur().select("media.items", 0); break;
            case Screen::Browser: build_browser(arg); cur().select("browser.items", 0); break;
            default: break;
        }
        return Event::None;
    }
    if (name == "cat") {
        if (arg == "storage") games_bytes_ = -1;
        if (arg == "network" && net_state_ == 0) {
            net_state_ = 1;
            net_future_ = std::async(std::launch::async, probe_network);
        }
        build_settings(arg);
        cur().select("settings.rows", 0);
        return Event::None;
    }

    if (name == "open" || name == "sopen") {
        const auto& src = name == "open" ? lib_items_ : search_items_;
        const int i = idx_of(src.size());
        if (i >= 0) open_details(src[static_cast<size_t>(i)]);
        return Event::None;
    }
    if (name == "fav") {
        const int i = idx_of(lib_items_.size());
        if (i >= 0) {
            const bool now = d_.stats.toggle_favorite(lib_items_[static_cast<size_t>(i)].app.id);
            notify(now ? tr("Adicionado aos favoritos", "Added to favorites")
                       : tr("Removido dos favoritos", "Removed from favorites"),
                   lib_items_[static_cast<size_t>(i)].app.name);
            library_dirty_ = true;
            rebuild_current();
        }
        return Event::None;
    }
    if (name == "storeinfo") {
        for (const auto* list : {&d_.library.games(), &d_.library.apps()})
            for (const auto& e : *list)
                if (e.app.id == arg) { open_details(e); return Event::None; }
        return Event::None;
    }
    if (name == "store") {
        const StoreItem* s = store_item(arg);
        if (!s) return Event::None;
        if (s->installed && !s->update) return dispatch("storeinfo:" + arg);
        std::string err;
        if (d_.store.install(arg, err)) notify(tr("Download iniciado", "Download started"), s->name);
        else notify(tr("Não foi possível instalar", "Cannot install"), err);
        build_store(tab_[static_cast<int>(Screen::Store)]);
        return Event::None;
    }
    if (name == "mlaunch") {
        const int i = idx_of(media_entries_.size());
        if (i < 0) return Event::None;
        const LibraryEntry& e = media_entries_[static_cast<size_t>(i)];
        if (e.app.exec.empty()) {
            notify(e.app.name, tr("Nenhum executável configurado em media.ini.", "No executable set in media.ini."));
            return Event::None;
        }
        launch_ = e;
        return Event::Launch;
    }
    if (name == "mfile") {
        const int i = idx_of(media_files_.size());
        if (i < 0) return Event::None;
        const MediaFile& f = media_files_[static_cast<size_t>(i)];
        if (f.is_image) {
            cur().model().set_var("viewer", f.path);
        } else {
            notify(f.title, tr("Reprodução requer um player em media/<id>/media.ini.", "Playback needs a player in media/<id>/media.ini."));
        }
        return Event::None;
    }
    if (name == "play") {
        if (!details_valid_) return Event::None;
        if (details_.app.exec.empty()) {
            notify(details_.app.name, tr("Sem executável no app.ini.", "No executable in app.ini."));
            return Event::None;
        }
        launch_ = details_;
        return Event::Launch;
    }
    if (name == "togglefav") {
        if (details_valid_) {
            d_.stats.toggle_favorite(details_.app.id);
            library_dirty_ = true;
            show_details(details_);
        }
        return Event::None;
    }
    if (name == "uninstall") {
        cur().model().set_var("d.confirm", "1");
        cur().refresh();
        cur().focus("confirm_nav");
        cur().select("confirm_nav", 0);
        return Event::None;
    }
    if (name == "confirm_no") return go_back();
    if (name == "confirm_yes") {
        std::string err;
        if (details_valid_ && d_.library.remove(details_, err)) {
            notify(tr("Desinstalado", "Uninstalled"), details_.app.name);
            library_dirty_ = true;
            details_valid_ = false;
            screen_ = Screen::None;
            return Event::Home;
        }
        notify(tr("Falha ao desinstalar", "Uninstall failed"), err);
        return go_back();
    }
    if (name == "go") {
        const int i = idx_of(browser_urls_.size());
        return i >= 0 ? start_browse(browser_urls_[static_cast<size_t>(i)]) : Event::None;
    }
    if (name == "kb") {
        kb_for_url_ = screen_ == Screen::Browser;
        if (kb_for_url_) kb_.open(tr("Pesquisar ou digitar endereço", "Search or enter address"), "", 200);
        else kb_.open(tr("Pesquisar", "Search"), query_, 24);
        return Event::None;
    }
    if (name == "clear") {
        d_.notes.clear();
        build_notifications();
        return Event::None;
    }
    if (name == "set") return settings_command(arg);
    return Event::None;
}

Hub::Event Hub::handle(InputAction a) {
    if (screen_ == Screen::None) return Event::Home;

    if (kb_.active()) {
        const auto r = kb_.handle(a);
        if (kb_for_url_) {
            if (r == VKeyboard::Result::Done) return start_browse(kb_.text());
            return Event::None;
        }
        if (r == VKeyboard::Result::Done) {
            query_ = kb_.text();
            build_search();
        } else if (r == VKeyboard::Result::Cancelled) {
            if (query_.empty()) { screen_ = Screen::None; return Event::Home; }
            build_search();
        }
        return Event::None;
    }
    if (a == InputAction::NONE) return Event::None;

    switch (a) {
        case InputAction::UP: case InputAction::DOWN: case InputAction::LEFT: case InputAction::RIGHT:
        case InputAction::L1: case InputAction::R1:
            d_.audio.play("move"); break;
        case InputAction::CONFIRM: d_.audio.play("confirm"); break;
        case InputAction::BACK: d_.audio.play("back"); break;
        default: break;
    }
    return dispatch(cur().handle(a));
}

void Hub::update(float dt) {
    // Instalacoes continuam em segundo plano mesmo fora das telas do Hub.
    std::string id, err;
    bool ok = false;
    if (d_.store.poll_finished(id, ok, err)) {
        sync_store();
        const StoreItem* s = store_item(id);
        notify(ok ? tr("Instalação concluída", "Installation complete") : tr("Falha na instalação", "Installation failed"),
               ok ? (s ? s->name : id) : err);
        library_dirty_ = library_dirty_ || ok;
        if (screen_ != Screen::None) rebuild_current();
    }
    if (net_future_.valid() && net_future_.wait_for(std::chrono::seconds(0)) == std::future_status::ready) {
        net_state_ = net_future_.get() ? 2 : 3;
        if (screen_ == Screen::Settings) build_settings(tab_[static_cast<int>(Screen::Settings)]);
    }
    if (screen_ == Screen::None) return;

    kb_.update(dt);
    if (screen_ == Screen::Store && d_.store.busy()) {
        store_timer_ += dt;
        if (store_timer_ >= 0.15f) {
            store_timer_ = 0.f;
            build_store(tab_[static_cast<int>(Screen::Store)]);
        }
    }
    cur().update(dt);
}

void Hub::draw(Renderer& r) {
    if (screen_ == Screen::None) return;
    cur().draw(r);
    if (kb_.active()) { kb_.draw(r); return; }

    // Dicas de botoes estilo PS5 (substituem o texto de ajuda dos layouts).
    using uiw::Glyph;
    std::vector<uiw::HintItem> h;
    h.push_back({Glyph::Cross, tr("Selecionar", "Select")});
    h.push_back({Glyph::Circle, tr("Voltar", "Back")});
    if (screen_ == Screen::Library || screen_ == Screen::Games || screen_ == Screen::Applications ||
        screen_ == Screen::Store || screen_ == Screen::Media)
        h.push_back({Glyph::Options, tr("Opções", "Options")});
    if (screen_ == Screen::Library || screen_ == Screen::Store || screen_ == Screen::Games ||
        screen_ == Screen::Applications || screen_ == Screen::Media)
        h.push_back({Glyph::Shoulder, tr("Abas  L1/R1", "Tabs  L1/R1")});
    h.push_back({Glyph::Guide, tr("Início", "Home")});
    uiw::hints(r, h);
}

void Hub::close() {
    screen_ = Screen::None;
    history_.clear();
}

// ------------------------------------------------------------- navegador ----

void Hub::load_browser_data() {
    bookmarks_.clear();
    browser_history_.clear();
    const std::string bm = burpos::data_dir() + "/bookmarks.cfg";
    if (!fs::exists(bm)) {
        std::ofstream out(burpos::data_file("bookmarks.cfg"));  // padrao editavel: Titulo<TAB>URL
        out << "Google\thttps://www.google.com\nYouTube\thttps://www.youtube.com\n"
               "Wikipedia\thttps://pt.wikipedia.org\nGitHub\thttps://github.com\nTwitch\thttps://www.twitch.tv\n";
    }
    std::ifstream in(bm);
    std::string line;
    while (std::getline(in, line)) {
        const auto tab = line.find('\t');
        if (tab == std::string::npos) continue;
        const std::string url = burpos::browser::normalize_url(trim(line.substr(tab + 1)));
        if (!url.empty()) bookmarks_.push_back({trim(line.substr(0, tab)), url});
    }
    std::ifstream hist(burpos::data_dir() + "/history.cfg");
    while (std::getline(hist, line))
        if (!trim(line).empty() && browser_history_.size() < 12) browser_history_.push_back(trim(line));
}

void Hub::save_history() const {
    std::ofstream out(burpos::data_file("history.cfg"), std::ios::trunc);
    for (const auto& h : browser_history_) out << h << '\n';
}

void Hub::build_browser(const std::string& tab) {
    tab_[static_cast<int>(Screen::Browser)] = tab;
    browser_urls_.clear();
    std::vector<Fields> rows;
    auto host_of = [](const std::string& url) {
        const auto s = url.find("://");
        const std::string rest = s == std::string::npos ? url : url.substr(s + 3);
        return rest.substr(0, rest.find('/'));
    };
    auto add = [&](const std::string& title, const std::string& url) {
        Fields f;
        f["title"] = title.empty() ? host_of(url) : title;
        f["subtitle"] = host_of(url);
        f["initial"] = f["title"].substr(0, 1);
        f["cmd"] = "go:" + std::to_string(browser_urls_.size());
        browser_urls_.push_back(url);
        rows.push_back(std::move(f));
    };
    if (tab == "history") for (const auto& h : browser_history_) add("", h);
    else for (const auto& b : bookmarks_) add(b.title, b.url);

    auto& m = model_of(Screen::Browser);
    m.set_rows("browser.items", std::move(rows));
    m.set_var("browser.empty", browser_urls_.empty() ? "1" : "");
    screens_[static_cast<int>(Screen::Browser)].refresh();
}

Hub::Event Hub::start_browse(const std::string& raw) {
    const std::string url = burpos::browser::normalize_url(raw);
    if (url.empty()) {
        notify(tr("Endereço inválido", "Invalid address"), raw);
        return Event::None;
    }
    browser_history_.erase(std::remove(browser_history_.begin(), browser_history_.end(), url), browser_history_.end());
    browser_history_.insert(browser_history_.begin(), url);
    if (browser_history_.size() > 12) browser_history_.pop_back();
    save_history();
    browse_url_ = url;
    screen_ = Screen::None;
    return Event::Browse;
}
