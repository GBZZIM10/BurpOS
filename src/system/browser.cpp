#include "system/browser.hpp"

#include <cctype>
#include <cstdio>
#include <filesystem>

#include "core/paths.hpp"

namespace burpos::browser {

namespace {

std::string trim(const std::string& s) {
    const auto a = s.find_first_not_of(" \t\r\n");
    if (a == std::string::npos) return {};
    return s.substr(a, s.find_last_not_of(" \t\r\n") - a + 1);
}

std::string lower(std::string s) {
    for (char& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return s;
}

std::string encode(const std::string& s) {
    std::string out;
    char b[4];
    for (unsigned char c : s) {
        if (std::isalnum(c) || c == '-' || c == '.' || c == '_' || c == '~') out += static_cast<char>(c);
        else if (c == ' ') out += '+';
        else { std::snprintf(b, sizeof b, "%%%02X", c); out += b; }
    }
    return out;
}

}  // namespace

std::string normalize_url(const std::string& text) {
    const std::string t = trim(text);
    if (t.empty() || t.size() > 2000) return {};

    const std::string low = lower(t);
    const bool http = low.rfind("http://", 0) == 0 || low.rfind("https://", 0) == 0;
    if (!http && low.find("://") != std::string::npos) return {};  // file:, ftp:, etc. nao
    for (unsigned char c : t)
        if (c < 0x20 || c == 0x7f) return {};

    const bool has_space = t.find(' ') != std::string::npos;
    if (http && !has_space) return t;

    const bool host_like = !has_space && std::isalnum(static_cast<unsigned char>(t[0])) &&
                           (t.find('.') != std::string::npos || low.rfind("localhost", 0) == 0);
    if (host_like) return (low.rfind("localhost", 0) == 0 ? "http://" : "https://") + t;

    return "https://www.google.com/search?q=" + encode(t);  // busca padrao
}

bool build_launch(const std::string& url, Launch& out, std::string& error) {
    const std::string safe = normalize_url(url);
    if (safe.empty() || safe.rfind("http", 0) != 0) {
        error = "Endereço inválido.";
        return false;
    }
    std::string kind;
    out.exec = find_executable(kind);
    if (out.exec.empty()) {
        error = "Nenhum navegador encontrado (Edge/Chrome no Windows; Chromium/Firefox no FreeBSD).";
        return false;
    }

    // Perfil proprio: evita reutilizar um navegador ja aberto (o processo sairia na hora).
    const std::string profile = (std::filesystem::path(data_dir()) / "browser-profile").string();
    std::error_code ec;
    std::filesystem::create_directories(profile, ec);

    out.args.clear();
    if (kind == "firefox") {
        out.args = {"--kiosk", "--no-remote", "--profile", profile, safe};
    } else if (kind == "edge") {
        out.args = {"--kiosk", "--edge-kiosk-type=fullscreen", "--no-first-run", "--user-data-dir=" + profile, safe};
    } else {  // chrome / chromium
        out.args = {"--kiosk", "--no-first-run", "--disable-infobars", "--user-data-dir=" + profile, safe};
    }
    return true;
}

}  // namespace burpos::browser
