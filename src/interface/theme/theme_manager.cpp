#include "interface/theme/theme_manager.hpp"

#include <tinyxml2.h>

#include <cstdlib>

namespace burpos {

bool parse_hex_color(const std::string& value, ui::Color& out) {
    if (value.size() != 7 && value.size() != 9) return false;
    if (value[0] != '#') return false;
    char* end = nullptr;
    const unsigned long v = std::strtoul(value.c_str() + 1, &end, 16);
    if (end == value.c_str() + 1 || *end != '\0') return false;
    if (value.size() == 7) {
        out = {static_cast<uint8_t>((v >> 16) & 255), static_cast<uint8_t>((v >> 8) & 255),
               static_cast<uint8_t>(v & 255), 255};
    } else {
        out = {static_cast<uint8_t>((v >> 24) & 255), static_cast<uint8_t>((v >> 16) & 255),
               static_cast<uint8_t>((v >> 8) & 255), static_cast<uint8_t>(v & 255)};
    }
    return true;
}

ThemeManager& ThemeManager::instance() {
    static ThemeManager t;
    return t;
}

bool ThemeManager::load(const std::string& path) {
    tinyxml2::XMLDocument doc;
    if (doc.LoadFile(path.c_str()) != tinyxml2::XML_SUCCESS) return false;
    const auto* root = doc.RootElement();
    if (!root) return false;

    std::unordered_map<std::string, ui::Color> colors;
    std::unordered_map<std::string, float> numbers;
    if (const auto* list = root->FirstChildElement("colors")) {
        for (const auto* c = list->FirstChildElement("color"); c; c = c->NextSiblingElement("color")) {
            const char* name = c->Attribute("name");
            const char* value = c->Attribute("value");
            ui::Color col;
            if (name && value && parse_hex_color(value, col)) colors[name] = col;
        }
    }
    if (const auto* list = root->FirstChildElement("numbers")) {
        for (const auto* n = list->FirstChildElement("number"); n; n = n->NextSiblingElement("number")) {
            const char* name = n->Attribute("name");
            float v = 0.f;
            if (name && n->QueryFloatAttribute("value", &v) == tinyxml2::XML_SUCCESS) numbers[name] = v;
        }
    }
    colors_ = std::move(colors);
    numbers_ = std::move(numbers);
    path_ = path;
    return true;
}

ui::Color ThemeManager::color(const std::string& name, ui::Color fallback) const {
    auto it = colors_.find(name);
    return it == colors_.end() ? fallback : it->second;
}

float ThemeManager::number(const std::string& name, float fallback) const {
    auto it = numbers_.find(name);
    return it == numbers_.end() ? fallback : it->second;
}

}  // namespace burpos
