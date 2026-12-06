#include <cstdlib>
#include <sstream>
#include <string>

#include <unistd.h>

#include "system/browser.hpp"

namespace burpos::browser {

std::string find_executable(std::string& kind) {
    struct Candidate { const char* name; const char* kind; };
    static const Candidate names[] = {{"chrome", "chromium"},   {"chromium", "chromium"},
                                      {"chromium-browser", "chromium"}, {"firefox", "firefox"}};

    std::string path = std::getenv("PATH") ? std::getenv("PATH") : "";
    path += ":/usr/local/bin:/usr/bin";

    for (const auto& n : names) {
        std::stringstream ss(path);
        std::string dir;
        while (std::getline(ss, dir, ':')) {
            if (dir.empty()) continue;
            const std::string full = dir + "/" + n.name;
            if (access(full.c_str(), X_OK) == 0) {
                kind = n.kind;
                return full;
            }
        }
    }
    return {};
}

}  // namespace burpos::browser
