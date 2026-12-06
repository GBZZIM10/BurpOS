#pragma once

#include <string>
#include <vector>

#include "interface/screens.hpp"

struct LibraryEntry {
    AppEntry app;
    std::string dir;
    bool system = false;  // veio de apps/: nunca pode ser excluido
};

class Library {
public:
    explicit Library(std::string root = ".");
    void reload();
    bool remove(const LibraryEntry& entry, std::string& error);
    const std::vector<LibraryEntry>& apps() const { return apps_; }
    const std::vector<LibraryEntry>& games() const { return games_; }

private:
    std::string root_;
    std::vector<LibraryEntry> apps_, games_;
};
