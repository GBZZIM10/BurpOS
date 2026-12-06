#include "profiles.hpp"

#include <algorithm>
#include <cstdlib>
#include <filesystem>
#include <fstream>

ProfileStore::ProfileStore() {
    const char* data = std::getenv("BURPOS_DATA");

    if (data && *data) {
        dir_ = data;
    } else {
        const char* home = std::getenv("HOME");

#ifdef _WIN32
        if (!home || !*home) {
            home = std::getenv("USERPROFILE");
        }
#endif

        dir_ = std::string(home && *home ? home : ".") + "/.burpos";
    }

    path_ = (std::filesystem::path(dir_) / "profiles.cfg").string();
}

std::string ProfileStore::clean_name(std::string s) {
    for (char& c : s) {
        if (c == '\t' || c == '\n' || c == '\r') {
            c = ' ';
        }
    }

    const auto b = s.find_first_not_of(' ');

    if (b == std::string::npos) {
        return "";
    }

    s = s.substr(b, s.find_last_not_of(' ') - b + 1);

    if (s.size() > 24) {
        size_t n = 24;

        while (n > 0 &&
               (static_cast<unsigned char>(s[n]) & 0xC0) == 0x80) {
            --n;
        }

        s.resize(n);
    }

    return s;
}

bool ProfileStore::load() {
    profiles.clear();
    last = 0;

    std::ifstream in(path_);
    std::string line;

    while (in && std::getline(in, line)) {
        if (line.rfind("last=", 0) == 0) {
            last = std::atoi(line.c_str() + 5);
            continue;
        }

        const auto tab = line.find('\t');

        if (tab == std::string::npos) {
            continue;
        }

        Profile p;

        p.avatar = std::atoi(line.c_str() + tab + 1);
        p.name = clean_name(line.substr(0, tab));

        if (!p.name.empty() &&
            static_cast<int>(profiles.size()) < kMax) {
            profiles.push_back(p);
        }
    }

    const bool had = !profiles.empty();

    if (!had) {
        profiles.push_back({"Jogador", 0});
    }

    last = std::clamp(
        last,
        0,
        static_cast<int>(profiles.size()) - 1
    );

    return had;
}

bool ProfileStore::save() const {
    std::error_code ec;

    std::filesystem::create_directories(dir_, ec);

    if (ec) {
        return false;
    }

    std::ofstream out(path_, std::ios::trunc);

    if (!out) {
        return false;
    }

    out << "last=" << last << "\n";

    for (const auto& p : profiles) {
        out << clean_name(p.name)
            << '\t'
            << p.avatar
            << "\n";
    }

    return static_cast<bool>(out);
}