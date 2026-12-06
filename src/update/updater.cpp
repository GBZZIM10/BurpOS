#include "update/updater.hpp"

#include <curl/curl.h>
#include <openssl/evp.h>

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <regex>
#include <sstream>
#include <vector>

#include "core/paths.hpp"

#ifndef BURPOS_GITHUB_REPOSITORY
#define BURPOS_GITHUB_REPOSITORY ""
#endif

namespace fs = std::filesystem;
namespace {
struct Buffer { std::string data; };
size_t write_string(char* p, size_t s, size_t n, void* u) {
    auto* b = static_cast<Buffer*>(u); const size_t bytes = s * n;
    b->data.append(p, bytes); return bytes;
}
size_t write_file(char* p, size_t s, size_t n, void* u) {
    auto* f = static_cast<std::ofstream*>(u); const size_t bytes = s * n;
    f->write(p, static_cast<std::streamsize>(bytes)); return *f ? bytes : 0;
}
std::string json_string(const std::string& obj, const std::string& key) {
    const std::regex re("\\\"" + key + "\\\"\\s*:\\s*\\\"((?:\\\\.|[^\\\"\\\\])*)\\\"");
    std::smatch m; if (!std::regex_search(obj, m, re)) return {};
    std::string v = m[1].str();
    for (size_t p = 0; (p = v.find("\\n", p)) != std::string::npos;) v.replace(p, 2, "\n");
    for (size_t p = 0; (p = v.find("\\r", p)) != std::string::npos;) v.replace(p, 2, "\r");
    for (size_t p = 0; (p = v.find("\\\"", p)) != std::string::npos;) v.replace(p, 2, "\"");
    return v;
}
std::string repository() {
    if (const char* e = std::getenv("BURPOS_GITHUB_REPOSITORY"); e && *e) return e;
    return BURPOS_GITHUB_REPOSITORY;
}
std::string platform_asset() {
#if defined(_WIN32)
    return "burpos-stable-windows-x64.zip";
#elif defined(__FreeBSD__)
    return "burpos-stable-freebsd-x64.tar.gz";
#else
    return {};
#endif
}
std::vector<unsigned long long> version_parts(const std::string& v) {
    std::vector<unsigned long long> out; std::stringstream ss(v); std::string part;
    while (std::getline(ss, part, '.')) {
        size_t end = part.find_first_not_of("0123456789");
        if (end != std::string::npos) part.resize(end);
        try { out.push_back(part.empty() ? 0ULL : std::stoull(part)); } catch (...) { out.push_back(0); }
    }
    return out;
}
bool newer(const std::string& remote, const std::string& local) {
    auto a = version_parts(remote), b = version_parts(local);
    const size_t n = std::max(a.size(), b.size()); a.resize(n); b.resize(n);
    return std::lexicographical_compare(b.begin(), b.end(), a.begin(), a.end());
}
bool sha256_file(const fs::path& path, std::string& hex) {
    std::ifstream in(path, std::ios::binary); if (!in) return false;
    EVP_MD_CTX* ctx = EVP_MD_CTX_new(); if (!ctx) return false;
    bool ok = EVP_DigestInit_ex(ctx, EVP_sha256(), nullptr) == 1;
    char buf[64 * 1024];
    while (ok && in) { in.read(buf, sizeof buf); const auto got = in.gcount(); if (got > 0) ok = EVP_DigestUpdate(ctx, buf, static_cast<size_t>(got)) == 1; }
    unsigned char digest[EVP_MAX_MD_SIZE]; unsigned int len = 0;
    ok = ok && EVP_DigestFinal_ex(ctx, digest, &len) == 1; EVP_MD_CTX_free(ctx);
    if (!ok || len != 32) return false;
    static const char* h = "0123456789abcdef"; hex.clear();
    for (unsigned int i = 0; i < len; ++i) { hex += h[digest[i] >> 4]; hex += h[digest[i] & 15]; }
    return true;
}
bool request(const std::string& url, Buffer& out) {
    CURL* c = curl_easy_init(); if (!c) return false;
    curl_easy_setopt(c, CURLOPT_URL, url.c_str()); curl_easy_setopt(c, CURLOPT_FOLLOWLOCATION, 1L);
    curl_easy_setopt(c, CURLOPT_CONNECTTIMEOUT, 12L); curl_easy_setopt(c, CURLOPT_TIMEOUT, 30L);
    curl_easy_setopt(c, CURLOPT_USERAGENT, "BurpOS-Updater/1.0");
    curl_easy_setopt(c, CURLOPT_WRITEFUNCTION, write_string); curl_easy_setopt(c, CURLOPT_WRITEDATA, &out);
    const CURLcode rc = curl_easy_perform(c); long status = 0; curl_easy_getinfo(c, CURLINFO_RESPONSE_CODE, &status);
    curl_easy_cleanup(c); return rc == CURLE_OK && status == 200;
}
}

UpdateInfo UpdateService::check(const std::string& currentVersion) {
    info_ = {}; info_.state = UpdateState::Failed;
    const std::string repo = repository();
    if (repo.empty() || repo.find('/') == std::string::npos || repo.find(' ') != std::string::npos) {
        info_.message = "Configure BURPOS_GITHUB_REPOSITORY com owner/repo para habilitar atualizações."; return info_;
    }
    const std::string assetName = platform_asset();
    if (assetName.empty()) { info_.message = "Plataforma não suportada pelo atualizador OTA."; return info_; }
    Buffer response;
    if (!request("https://api.github.com/repos/" + repo + "/releases/latest", response)) {
        info_.message = "Não foi possível consultar o GitHub Releases. Verifique a rede, o repositório e os limites da API."; return info_;
    }
    info_.version = json_string(response.data, "tag_name");
    if (!info_.version.empty() && (info_.version[0] == 'v' || info_.version[0] == 'V')) info_.version.erase(0, 1);
    info_.release_notes = json_string(response.data, "body");
    // Localiza o objeto do asset pelo nome exato, sem aceitar URLs fornecidas pelo usuário.
    const auto assetsPos = response.data.find("\"assets\"");
    if (assetsPos != std::string::npos) {
        const std::string tail = response.data.substr(assetsPos);
        const auto namePos = tail.find("\"name\": \"" + assetName + "\"");
        if (namePos != std::string::npos) {
            const auto begin = tail.rfind('{', namePos); const auto end = tail.find('}', namePos);
            if (begin != std::string::npos && end != std::string::npos) {
                const std::string obj = tail.substr(begin, end - begin + 1);
                info_.download_url = json_string(obj, "browser_download_url");
                info_.sha256 = json_string(obj, "digest");
            }
        }
    }
    if (info_.version.empty() || info_.download_url.empty()) {
        info_.message = "Release Stable encontrada, mas falta o asset obrigatório: " + assetName; return info_;
    }
    if (!newer(info_.version, currentVersion)) {
        info_.state = UpdateState::NoUpdate; info_.message = "O BurpOS já está atualizado."; return info_;
    }
    if (info_.sha256.rfind("sha256:", 0) != 0 || info_.sha256.size() != 71) {
        info_.message = "O asset não possui digest SHA-256 publicado pelo GitHub. Atualização recusada por segurança."; return info_;
    }
    info_.sha256.erase(0, 7); info_.state = UpdateState::Available;
    info_.message = "BurpOS " + info_.version + " disponível para download."; return info_;
}

UpdateInfo UpdateService::download() {
    if (info_.state != UpdateState::Available || info_.download_url.empty()) {
        info_.state = UpdateState::Failed; info_.message = "Nenhuma atualização validada para baixar."; return info_;
    }
    fs::path root;
    try { root = fs::path(burpos::data_dir()) / "updates"; }
    catch (...) { root = fs::temp_directory_path() / "burpos-updates"; }
    std::error_code ec; fs::create_directories(root, ec);
    if (ec) { info_.state = UpdateState::Failed; info_.message = "Não foi possível criar a pasta de atualizações."; return info_; }
    const fs::path target = root / ("burpos-" + info_.version + (platform_asset().ends_with(".zip") ? ".zip" : ".tar.gz"));
    std::ofstream out(target, std::ios::binary | std::ios::trunc);
    if (!out) { info_.state = UpdateState::Failed; info_.message = "Não foi possível criar o arquivo de download."; return info_; }
    CURL* c = curl_easy_init(); if (!c) { out.close(); fs::remove(target, ec); info_.state = UpdateState::Failed; info_.message = "Falha ao iniciar o download."; return info_; }
    curl_easy_setopt(c, CURLOPT_URL, info_.download_url.c_str()); curl_easy_setopt(c, CURLOPT_FOLLOWLOCATION, 1L);
    curl_easy_setopt(c, CURLOPT_CONNECTTIMEOUT, 15L); curl_easy_setopt(c, CURLOPT_TIMEOUT, 900L);
    curl_easy_setopt(c, CURLOPT_USERAGENT, "BurpOS-Updater/1.0"); curl_easy_setopt(c, CURLOPT_WRITEFUNCTION, write_file); curl_easy_setopt(c, CURLOPT_WRITEDATA, &out);
    const CURLcode rc = curl_easy_perform(c); long status = 0; curl_easy_getinfo(c, CURLINFO_RESPONSE_CODE, &status); curl_easy_cleanup(c); out.close();
    std::string actual;
    if (rc != CURLE_OK || status != 200 || !sha256_file(target, actual) || actual != info_.sha256) {
        fs::remove(target, ec); info_.state = UpdateState::Failed;
        info_.message = "Download incompleto ou SHA-256 divergente. O pacote foi descartado."; return info_;
    }
    info_.package = target.string(); info_.state = UpdateState::Ready; info_.progress = 100.0f;
    info_.message = "Pacote baixado e validado. A instalação requer o instalador privilegiado da plataforma.";
    return info_;
}
