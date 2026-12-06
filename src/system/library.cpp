#include "system/library.hpp"

#include <algorithm>
#include <filesystem>
#include <fstream>

namespace fs = std::filesystem;

namespace {

std::string trim(const std::string& s) {
    const auto a = s.find_first_not_of(" \t\r\n");
    if (a == std::string::npos) return {};
    return s.substr(a, s.find_last_not_of(" \t\r\n") - a + 1);
}

bool read_manifest(const fs::path& dir, AppEntry& out) {
    // Accept both manifest names used by existing BurpOS packages.
    std::ifstream in(dir / "app.ini");
    if (!in) in.open(dir / "app.cfg");
    if (!in) return false;
    out = {};
    std::string line;
    while (std::getline(in, line)) {
        const auto eq = line.find('=');
        if (line.empty() || line[0] == '#' || eq == std::string::npos) continue;
        const std::string key = trim(line.substr(0, eq));
        const std::string value = trim(line.substr(eq + 1));
        if (key == "name") out.name = value;
        else if (key == "description" || key == "desc") out.description = value;
        else if (key == "exec") out.exec = value;
        else if (key == "cover") out.cover = value;
        else if (key == "art") out.art = value;
        else if (key == "version") out.version = value;
        else if (key == "category") out.category = value;
    }
    if (out.name.empty()) out.name = dir.filename().string();
    out.id = dir.filename().string();

    // Caminhos relativos valem a partir da pasta do proprio app.
    auto resolve = [&](std::string& p) {
        if (p.empty() || fs::path(p).is_absolute() || p.find("://") != std::string::npos) return;
        std::error_code ec;
        const fs::path full = fs::absolute(dir / p, ec);
        if (!ec) p = full.string();
    };
    resolve(out.exec);
    resolve(out.cover);
    resolve(out.art);
    return true;
}

std::vector<LibraryEntry> scan(const fs::path& base, bool system) {
    std::vector<LibraryEntry> list;
    std::error_code ec;
    std::vector<fs::path> seen;
    for (fs::directory_iterator it(base, ec), end; !ec && it != end; it.increment(ec)) {
        std::error_code item_ec;
        if (it->is_symlink(item_ec) || !it->is_directory(item_ec)) continue;
        const fs::path canonical_dir = fs::weakly_canonical(it->path(), item_ec);
        if (!item_ec && std::find(seen.begin(), seen.end(), canonical_dir) != seen.end()) continue;
        if (!item_ec) seen.push_back(canonical_dir);
        LibraryEntry e;
        if (!read_manifest(it->path(), e.app)) continue;
        e.dir = it->path().string();
        e.system = system;
        list.push_back(std::move(e));
    }
    std::sort(list.begin(), list.end(), [](const LibraryEntry& a, const LibraryEntry& b) {
        return a.app.name < b.app.name;
    });
    return list;
}

}

Library::Library(std::string root) : root_(std::move(root)) {
    std::error_code ec;
    fs::create_directories(fs::path(root_) / "apps", ec);
    fs::create_directories(fs::path(root_) / "common" / "games", ec);
    reload();
}

void Library::reload() {
    apps_ = scan(fs::path(root_) / "apps", true);
    games_ = scan(fs::path(root_) / "common" / "games", false);
}

bool Library::remove(const LibraryEntry& entry, std::string& error) {
    if (entry.system) {
        error = "Apps do sistema não podem ser excluídos.";
        return false;
    }
    // So apaga o que for filho direto de common/games.
    std::error_code ec;
    const fs::path games = fs::canonical(fs::path(root_) / "common" / "games", ec);
    if (ec) { error = ec.message(); return false; }
    const fs::path target = fs::canonical(entry.dir, ec);
    if (ec) { error = ec.message(); return false; }
    if (target.parent_path() != games) {
        error = "Pasta fora de common/games.";
        return false;
    }
    fs::remove_all(target, ec);
    if (ec) { error = ec.message(); return false; }
    reload();
    return true;
}
