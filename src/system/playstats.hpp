#pragma once
// playstats.hpp - ultimo uso, tempo de jogo e favoritos (persistente em playstats.cfg).

#include <ctime>
#include <string>
#include <unordered_map>

class PlayStats {
public:
    PlayStats();

    void record_launch(const std::string& id);
    void record_exit(const std::string& id, double seconds);

    std::time_t last_played(const std::string& id) const;
    double playtime(const std::string& id) const;
    bool favorite(const std::string& id) const;
    bool toggle_favorite(const std::string& id);  // devolve o novo estado

    static std::string format_playtime(double seconds, bool english);
    static std::string format_last(std::time_t t, bool english);

private:
    struct Entry {
        std::time_t last = 0;
        double seconds = 0.0;
        bool fav = false;
    };
    void load();
    void save() const;

    std::string path_;
    std::unordered_map<std::string, Entry> data_;
};
