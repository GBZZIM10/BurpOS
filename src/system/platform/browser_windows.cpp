#include <cstdlib>
#include <filesystem>
#include <string>
#include <vector>

#include "system/browser.hpp"

namespace burpos::browser {

std::string find_executable(std::string& kind) {
    namespace fs = std::filesystem;
    auto env = [](const char* n) { const char* v = std::getenv(n); return std::string(v ? v : ""); };

    struct Candidate { std::string path, kind; };
    std::vector<Candidate> list;
    for (const char* var : {"ProgramFiles(x86)", "ProgramFiles"}) {
        const std::string base = env(var);
        if (base.empty()) continue;
        list.push_back({base + "\\Microsoft\\Edge\\Application\\msedge.exe", "edge"});
        list.push_back({base + "\\Google\\Chrome\\Application\\chrome.exe", "chrome"});
    }
    const std::string local = env("LOCALAPPDATA");
    if (!local.empty()) list.push_back({local + "\\Google\\Chrome\\Application\\chrome.exe", "chrome"});

    for (const auto& c : list) {
        std::error_code ec;
        if (fs::is_regular_file(c.path, ec)) {
            kind = c.kind;
            return c.path;
        }
    }
    return {};
}

}  // namespace burpos::browser
