#pragma once
// paths.hpp - diretorio de dados do BurpOS (mesma regra de ProfileStore/LanguageService).

#include <cstdlib>
#include <filesystem>
#include <string>

namespace burpos {

inline std::string data_dir() {
    if (const char* d = std::getenv("BURPOS_DATA"); d && *d) return d;
    const char* home = std::getenv("HOME");
#ifdef _WIN32
    if (!home || !*home) home = std::getenv("USERPROFILE");
#endif
    return std::string(home && *home ? home : ".") + "/.burpos";
}

inline std::string data_file(const std::string& name) {
    std::error_code ec;
    std::filesystem::create_directories(data_dir(), ec);
    return (std::filesystem::path(data_dir()) / name).string();
}

}  // namespace burpos
