#include "interface/layout/layout_loader.hpp"

namespace burpos::layout {

bool LayoutLoader::load(const std::string& path) {
    path_ = path;
    Node temporary;

    if (!parser_.load_file(path, temporary)) {
        // Mesmo com erro, observamos o arquivo para recarregar quando for corrigido.
        watched_.clear();
        watched_.push_back({path, {}});
        std::error_code ec;
        watched_.back().stamp = std::filesystem::last_write_time(path, ec);
        return false;
    }

    root_ = std::move(temporary);
    snapshot();
    return true;
}

void LayoutLoader::snapshot() {
    watched_.clear();
    for (const auto& f : parser_.files()) {
        std::error_code ec;
        watched_.push_back({f, std::filesystem::last_write_time(f, ec)});
    }
}

bool LayoutLoader::reload_if_changed() {
    for (const auto& w : watched_) {
        std::error_code ec;
        const auto now = std::filesystem::last_write_time(w.path, ec);
        if (!ec && now != w.stamp) return load(path_);
    }
    return false;
}

}  // namespace burpos::layout
