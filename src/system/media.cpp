#include "system/media.hpp"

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

std::string lower(std::string s) {
    std::transform(s.begin(), s.end(), s.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return s;
}

bool read_media_ini(const fs::path& dir, AppEntry& out) {
    std::ifstream in(dir / "media.ini");
    if (!in) return false;
    out = {};
    std::string line;
    while (std::getline(in, line)) {
        const auto eq = line.find('=');
        if (line.empty() || line[0] == '#' || eq == std::string::npos) continue;
        const std::string k = trim(line.substr(0, eq)), v = trim(line.substr(eq + 1));
        if (k == "name") out.name = v;
        else if (k == "description" || k == "desc") out.description = v;
        else if (k == "exec") out.exec = v;
        else if (k == "cover") out.cover = v;
        else if (k == "art") out.art = v;
        else if (k == "category") out.category = lower(v);
        else if (k == "version") out.version = v;
    }
    if (out.name.empty()) out.name = dir.filename().string();
    out.id = "media:" + dir.filename().string();
    auto resolve = [&](std::string& p) {
        if (p.empty() || fs::path(p).is_absolute()) return;
        std::error_code ec;
        const fs::path full = fs::absolute(dir / p, ec);
        if (!ec) p = full.string();
    };
    resolve(out.exec);
    resolve(out.cover);
    resolve(out.art);
    return true;
}

bool media_kind(const std::string& ext, bool& image) {
    static const char* imgs[] = {".png", ".jpg", ".jpeg", ".bmp", ".webp"};
    static const char* others[] = {".mp4", ".mkv", ".webm", ".avi", ".mp3", ".ogg", ".flac", ".wav"};
    for (const char* e : imgs) if (ext == e) { image = true; return true; }
    for (const char* e : others) if (ext == e) { image = false; return true; }
    return false;
}

}  // namespace

const std::vector<std::string>& MediaManager::categories() {
    static const std::vector<std::string> c = {"music", "video", "streaming", "gallery",
                                               "screenshots", "recordings"};
    return c;
}

MediaManager::MediaManager(std::string root) : root_(std::move(root)) {
    std::error_code ec;
    for (const auto& c : categories()) fs::create_directories(fs::path(root_) / "media" / c, ec);
    reload();
}

void MediaManager::reload() {
    entries_.clear();
    files_.clear();
    const fs::path base = fs::path(root_) / "media";
    std::error_code ec;
    for (fs::directory_iterator it(base, ec), end; !ec && it != end; it.increment(ec)) {
        std::error_code e2;
        if (it->is_symlink(e2) || !it->is_directory(e2)) continue;
        LibraryEntry le;
        if (read_media_ini(it->path(), le.app)) {
            le.dir = it->path().string();
            le.system = true;
            entries_.push_back(std::move(le));
        }
        // Arquivos soltos dentro das pastas de categoria.
        const std::string cat = it->path().filename().string();
        const auto& cats = categories();
        if (std::find(cats.begin(), cats.end(), cat) == cats.end()) continue;
        for (fs::directory_iterator f(it->path(), e2), fe; !e2 && f != fe; f.increment(e2)) {
            std::error_code e3;
            if (!f->is_regular_file(e3)) continue;
            bool image = false;
            if (!media_kind(lower(f->path().extension().string()), image)) continue;
            files_.push_back({f->path().stem().string(), f->path().string(), cat, image});
        }
    }
    auto by_name = [](const auto& a, const auto& b) { return a.app.name < b.app.name; };
    std::sort(entries_.begin(), entries_.end(), by_name);
    std::sort(files_.begin(), files_.end(),
              [](const MediaFile& a, const MediaFile& b) { return a.title < b.title; });
}
