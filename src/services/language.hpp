#pragma once
#include <string>
#include <unordered_map>

enum class Language { PortugueseBR, English };

class LanguageService {
public:
    static LanguageService& instance();
    void set(Language language);
    Language get() const { return language_; }
    void load();
    void save() const;
    std::string text(const std::string& key) const;
private:
    Language language_ = Language::PortugueseBR;
};