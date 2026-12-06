#pragma once

#include "interface/ui.hpp"

#include <string>
#include <unordered_map>
#include <vector>

namespace burpos::layout {

enum class ElementType {
    Screen,
    Panel,
    Text,
    Button,
    Image,
    Navigation,  // grupo horizontal de botoes (abas)
    Grid,        // grade de itens ligados a um dataset
    List,        // lista vertical ligada a um dataset
    Carousel,    // fileira horizontal ligada a um dataset
    Unknown
};

struct Dimension {
    float value = 0.f;
    bool percent = false;
    bool automatic = false;
    bool specified = false;  // false = atributo ausente no XML
};

struct Node {
    ElementType type = ElementType::Unknown;

    std::string id;
    std::string text;
    std::string source;
    std::string anchor = "top-left";
    std::string align = "left";   // texto: left | center | right
    std::string layout;           // "", "row" ou "column" (empilha os filhos)

    Dimension x, y, width, height;

    ui::Color background{0, 0, 0, 0};
    ui::Color color{255, 255, 255, 255};
    ui::Color gradient_to{0, 0, 0, 0};
    ui::Color border_color{255, 255, 255, 0};
    ui::Color focus_color{246, 249, 255, 255};
    ui::Color focus_background{0, 0, 0, 0};
    ui::Color active_background{0, 0, 0, 0};

    float radius = 0.f;
    float blur = 0.f;
    float spacing = 0.f;
    float font_size = 24.f;
    float opacity = 1.f;
    float border = 0.f;
    float shadow = 0.f;
    float dim = 0.f;
    float focus_scale = 1.f;
    float scroll_anchor = 0.5f;  // fracao da largura/altura onde fica o item selecionado
    float item_w = 0.f, item_h = 0.f;
    int columns = 1;

    bool bold = false;
    bool visible = true;
    bool fit = false;         // texto: encolhe para caber na largura
    bool text_shadow = false;
    bool cover = true;        // imagem: preencher (true) ou conter (false)
    bool tabs = false;        // grupo alvo dos botoes L1/R1

    // Interacao (strings de comando tratadas pelo codigo C++)
    std::string action;       // ao confirmar
    std::string options;      // ao apertar Options
    std::string on_select;    // ao mudar o item selecionado
    std::string bind;         // nome do dataset (List/Carousel/Grid)
    std::string show_if;      // "var", "!var" ou "{campo}"

    std::unordered_map<std::string, std::string> attributes;
    std::vector<Node> children;
};

}  // namespace burpos::layout
