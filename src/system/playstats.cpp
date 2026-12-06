#include "system/playstats.hpp"

#include <cstdio>
#include <fstream>
#include <sstream>

#include "core/paths.hpp"

PlayStats::PlayStats() {
    path_ = burpos::data_file("playstats.cfg");
    load();
}

void PlayStats::load() {
    std::ifstream in(path_);
    std::string line;
    while (in && std::getline(in, line)) {
        std::stringstream ss(line);
        std::string id, last, secs, fav;
        if (!std::getline(ss, id, '\t') || !std::getline(ss, last, '\t') ||
            !std::getline(ss, secs, '\t') || !std::getline(ss, fav, '\t'))
            continue;
        Entry e;
        e.last = static_cast<std::time_t>(std::atoll(last.c_str()));
        e.seconds = std::atof(secs.c_str());
        e.fav = fav == "1";
        data_[id] = e;
    }
}

void PlayStats::save() const {
    std::ofstream out(path_, std::ios::trunc);
    for (const auto& [id, e] : data_)
        out << id << '\t' << static_cast<long long>(e.last) << '\t' << e.seconds << '\t'
            << (e.fav ? 1 : 0) << '\n';
}

void PlayStats::record_launch(const std::string& id) {
    data_[id].last = std::time(nullptr);
    save();
}

void PlayStats::record_exit(const std::string& id, double seconds) {
    if (seconds > 0.0) data_[id].seconds += seconds;
    save();
}

std::time_t PlayStats::last_played(const std::string& id) const {
    auto it = data_.find(id);
    return it == data_.end() ? 0 : it->second.last;
}

double PlayStats::playtime(const std::string& id) const {
    auto it = data_.find(id);
    return it == data_.end() ? 0.0 : it->second.seconds;
}

bool PlayStats::favorite(const std::string& id) const {
    auto it = data_.find(id);
    return it != data_.end() && it->second.fav;
}

bool PlayStats::toggle_favorite(const std::string& id) {
    Entry& e = data_[id];
    e.fav = !e.fav;
    save();
    return e.fav;
}

std::string PlayStats::format_playtime(double seconds, bool en) {
    const long long m = static_cast<long long>(seconds / 60.0);
    char b[48];
    if (m < 1) return en ? "Less than a minute" : "Menos de um minuto";
    if (m < 60) std::snprintf(b, sizeof b, en ? "%lld min" : "%lld min", m);
    else std::snprintf(b, sizeof b, en ? "%lld h %lld min" : "%lld h %lld min", m / 60, m % 60);
    return b;
}

std::string PlayStats::format_last(std::time_t t, bool en) {
    if (t == 0) return en ? "Never played" : "Nunca jogado";
    const double days = std::difftime(std::time(nullptr), t) / 86400.0;
    if (days < 1.0) return en ? "Today" : "Hoje";
    if (days < 2.0) return en ? "Yesterday" : "Ontem";
    char b[48];
    std::snprintf(b, sizeof b, en ? "%d days ago" : "%d dias atrás", static_cast<int>(days));
    return b;
}
