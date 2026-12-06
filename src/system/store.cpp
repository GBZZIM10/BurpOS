#include "system/store.hpp"

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <sstream>

namespace fs = std::filesystem;

namespace {

std::string trim(const std::string& s) {
    const auto a = s.find_first_not_of(" \t\r\n");
    if (a == std::string::npos) return {};
    return s.substr(a, s.find_last_not_of(" \t\r\n") - a + 1);
}

// "1.2.10" > "1.2.9" (comparacao numerica por segmento)
bool newer(const std::string& a, const std::string& b) {
    auto parts = [](const std::string& v) {
        std::vector<int> out;
        std::stringstream ss(v);
        std::string tok;
        while (std::getline(ss, tok, '.')) out.push_back(std::atoi(tok.c_str()));
        return out;
    };
    return parts(a) > parts(b);
}

bool safe_id(const std::string& id) {
    return !id.empty() && id.find_first_of("/\\") == std::string::npos && id != "." && id != ".." &&
           id[0] != '.';
}

long long dir_bytes(const fs::path& p) {
    long long total = 0;
    std::error_code ec;
    for (fs::recursive_directory_iterator it(p, ec), end; !ec && it != end; it.increment(ec)) {
        std::error_code e2;
        if (it->is_regular_file(e2)) total += static_cast<long long>(it->file_size(e2));
    }
    return total;
}

}  // namespace

StoreCatalog::StoreCatalog(std::string root) : root_(std::move(root)) {
    std::error_code ec;
    fs::create_directories(fs::path(root_) / "store", ec);
}

StoreCatalog::~StoreCatalog() {
    if (worker_.joinable()) worker_.join();
}

void StoreCatalog::reload(const Library& library) {
    items_.clear();
    const fs::path base = fs::path(root_) / "store";
    std::error_code ec;
    for (fs::directory_iterator it(base, ec), end; !ec && it != end; it.increment(ec)) {
        std::error_code e2;
        if (!it->is_directory(e2) || it->path().filename().string()[0] == '.') continue;
        std::ifstream in(it->path() / "store.ini");
        if (!in) continue;

        StoreItem item;
        item.id = it->path().filename().string();
        std::string line;
        while (std::getline(in, line)) {
            const auto eq = line.find('=');
            if (line.empty() || line[0] == '#' || eq == std::string::npos) continue;
            const std::string k = trim(line.substr(0, eq)), v = trim(line.substr(eq + 1));
            if (k == "name") item.name = v;
            else if (k == "description" || k == "desc") item.description = v;
            else if (k == "version") item.version = v;
            else if (k == "category") item.category = v;
            else if (k == "cover") item.cover = v;
            else if (k == "art") item.art = v;
        }
        if (item.name.empty()) item.name = item.id;
        if (item.category.empty()) item.category = "game";
        auto resolve = [&](std::string& p) {
            if (p.empty() || fs::path(p).is_absolute()) return;
            std::error_code e3;
            const fs::path full = fs::absolute(it->path() / p, e3);
            if (!e3) p = full.string();
        };
        resolve(item.cover);
        resolve(item.art);
        item.package = (it->path() / "package").string();
        item.size = dir_bytes(item.package);

        for (const auto* list : {&library.games(), &library.apps()}) {
            for (const auto& e : *list) {
                if (e.app.id != item.id) continue;
                item.installed = true;
                item.update = !item.version.empty() && newer(item.version, e.app.version);
            }
        }
        items_.push_back(std::move(item));
    }
    std::sort(items_.begin(), items_.end(),
              [](const StoreItem& a, const StoreItem& b) { return a.name < b.name; });
}

float StoreCatalog::progress() const {
    const int total = total_.load();
    return total <= 0 ? 0.f : static_cast<float>(copied_.load()) / static_cast<float>(total);
}

bool StoreCatalog::install(const std::string& id, std::string& error) {
    if (running_.load()) {
        error = "Já existe uma instalação em andamento.";
        return false;
    }
    if (worker_.joinable()) worker_.join();

    auto it = std::find_if(items_.begin(), items_.end(), [&](const StoreItem& s) { return s.id == id; });
    if (it == items_.end() || !safe_id(id)) {
        error = "Item não encontrado no catálogo.";
        return false;
    }
    const fs::path src = it->package;
    std::error_code ec;
    if (!fs::is_directory(src, ec)) {
        error = "Pacote ausente: " + src.string();
        return false;
    }

    int total = 0;
    for (fs::recursive_directory_iterator f(src, ec), end; !ec && f != end; f.increment(ec)) {
        std::error_code e2;
        if (f->is_regular_file(e2)) ++total;
    }
    const fs::path staging = fs::path(root_) / "store" / ".staging" / id;
    const fs::path dest = fs::path(root_) / "common" / "games" / id;

    copied_ = 0;
    total_ = total;
    done_ = false;
    running_ = true;
    current_ = id;

    worker_ = std::thread([this, src, staging, dest] {
        std::error_code e;
        bool ok = true;
        std::string err;
        fs::remove_all(staging, e);
        fs::create_directories(staging, e);
        for (fs::recursive_directory_iterator f(src, e), end; !e && f != end; f.increment(e)) {
            const fs::path rel = fs::relative(f->path(), src, e);
            if (e) break;
            std::error_code e2;
            if (f->is_directory(e2)) {
                fs::create_directories(staging / rel, e2);
            } else if (f->is_regular_file(e2)) {
                fs::create_directories((staging / rel).parent_path(), e2);
                fs::copy_file(f->path(), staging / rel, fs::copy_options::overwrite_existing, e2);
                if (e2) { e = e2; break; }
                ++copied_;
            }
        }
        if (e) {
            ok = false;
            err = e.message();
        } else {
            fs::remove_all(dest, e);
            fs::create_directories(dest.parent_path(), e);
            fs::rename(staging, dest, e);
            if (e) { ok = false; err = e.message(); }
        }
        if (!ok) fs::remove_all(staging, e);
        {
            std::lock_guard<std::mutex> lock(mutex_);
            result_ok_ = ok;
            result_error_ = err;
        }
        running_ = false;
        done_ = true;
    });
    return true;
}

bool StoreCatalog::poll_finished(std::string& id, bool& ok, std::string& error) {
    if (!done_.load()) return false;
    if (worker_.joinable()) worker_.join();
    done_ = false;
    std::lock_guard<std::mutex> lock(mutex_);
    id = current_;
    ok = result_ok_;
    error = result_error_;
    return true;
}
