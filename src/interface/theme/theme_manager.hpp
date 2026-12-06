#pragma once
// theme_manager.hpp - paleta global lida de layouts/theme.xml.
// Nos layouts, qualquer cor pode ser escrita como $nome (ex.: background="$card").

#include <string>
#include <unordered_map>

#include "interface/ui.hpp"

namespace burpos {

class ThemeManager {
public:
    static ThemeManager& instance();

    bool load(const std::string& path);
    bool has(const std::string& name) const { return colors_.count(name) != 0; }
    ui::Color color(const std::string& name, ui::Color fallback = {255, 255, 255, 255}) const;
    float number(const std::string& name, float fallback) const;
    const std::string& path() const { return path_; }

private:
    std::unordered_map<std::string, ui::Color> colors_;
    std::unordered_map<std::string, float> numbers_;
    std::string path_;
};

// "#RRGGBB" ou "#RRGGBBAA" -> Color. Devolve false se invalido.
bool parse_hex_color(const std::string& value, ui::Color& out);

}  // namespace burpos
