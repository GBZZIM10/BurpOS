#include "interface/layout/xml_parser.hpp"

#include <tinyxml2.h>

#include <algorithm>
#include <cstdlib>
#include <filesystem>
#include <string>

#include "interface/theme/theme_manager.hpp"

namespace burpos::layout {

namespace {

using tinyxml2::XMLElement;

std::string attribute(const XMLElement* e, const char* name, const char* fallback = "") {
    const char* value = e->Attribute(name);
    return value ? value : fallback;
}

// Aceita "$nome" (numero do tema) alem de literais.
bool parse_number(const char* raw, float& out) {
    if (!raw) return false;
    std::string s(raw);
    if (!s.empty() && s[0] == '$') {
        const auto& theme = ThemeManager::instance();
        out = theme.number(s.substr(1), out);
        return true;
    }
    char* end = nullptr;
    const float v = std::strtof(s.c_str(), &end);
    if (end == s.c_str()) return false;
    out = v;
    return true;
}

float number(const XMLElement* e, const char* name, float fallback = 0.f) {
    float result = fallback;
    parse_number(e->Attribute(name), result);
    return result;
}

bool boolean(const XMLElement* e, const char* name, bool fallback) {
    bool result = fallback;
    e->QueryBoolAttribute(name, &result);
    return result;
}

Dimension dimension(const XMLElement* e, const char* name, float fallback = 0.f) {
    Dimension result;
    result.value = fallback;

    const char* raw = e->Attribute(name);
    if (!raw) return result;
    result.specified = true;

    std::string value(raw);
    if (value == "auto") {
        result.automatic = true;
        return result;
    }
    if (!value.empty() && value.back() == '%') {
        result.percent = true;
        value.pop_back();
    }
    parse_number(value.c_str(), result.value);
    return result;
}

// "#RRGGBB", "#RRGGBBAA", "$nome" ou "$nome:alpha" (alpha 0-255).
ui::Color color(const std::string& value, ui::Color fallback) {
    if (value.empty()) return fallback;
    if (value[0] == '$') {
        std::string name = value.substr(1);
        int alpha = -1;
        if (const auto colon = name.find(':'); colon != std::string::npos) {
            alpha = std::atoi(name.c_str() + colon + 1);
            name.resize(colon);
        }
        ui::Color c = ThemeManager::instance().color(name, fallback);
        if (alpha >= 0) c.a = static_cast<uint8_t>(std::clamp(alpha, 0, 255));
        return c;
    }
    ui::Color c;
    return parse_hex_color(value, c) ? c : fallback;
}

ElementType element_type(const char* name) {
    const std::string tag = name ? name : "";
    if (tag == "screen") return ElementType::Screen;
    if (tag == "panel") return ElementType::Panel;
    if (tag == "text") return ElementType::Text;
    if (tag == "button") return ElementType::Button;
    if (tag == "image") return ElementType::Image;
    if (tag == "navigation") return ElementType::Navigation;
    if (tag == "grid") return ElementType::Grid;
    if (tag == "list") return ElementType::List;
    if (tag == "carousel") return ElementType::Carousel;
    return ElementType::Unknown;
}

}  // namespace

XmlParser::XmlParser() = default;
XmlParser::~XmlParser() = default;

bool XmlParser::load_file(const std::string& path, Node& output) {
    error_.clear();
    files_.clear();
    docs_.clear();
    templates_.clear();
    scratch_ = std::make_unique<tinyxml2::XMLDocument>();

    auto doc = std::make_unique<tinyxml2::XMLDocument>();
    if (doc->LoadFile(path.c_str()) != tinyxml2::XML_SUCCESS) {
        error_ = doc->ErrorStr() ? doc->ErrorStr() : "Erro ao abrir XML";
        return false;
    }
    files_.push_back(path);
    const XMLElement* root = doc->RootElement();
    docs_.push_back(std::move(doc));

    const std::string base = std::filesystem::path(path).parent_path().string();
    return parse_root(root, base, output);
}

bool XmlParser::load_string(const std::string& xml, Node& output) {
    error_.clear();
    files_.clear();
    docs_.clear();
    templates_.clear();
    scratch_ = std::make_unique<tinyxml2::XMLDocument>();

    auto doc = std::make_unique<tinyxml2::XMLDocument>();
    if (doc->Parse(xml.c_str()) != tinyxml2::XML_SUCCESS) {
        error_ = doc->ErrorStr() ? doc->ErrorStr() : "XML inválido";
        return false;
    }
    const XMLElement* root = doc->RootElement();
    docs_.push_back(std::move(doc));
    return parse_root(root, ".", output);
}

bool XmlParser::parse_root(const XMLElement* root, const std::string& base_dir, Node& output) {
    if (!root || std::string(root->Name()) != "interface") {
        error_ = "O elemento raiz deve ser <interface>";
        return false;
    }
    if (!collect_templates(root, base_dir, 0)) return false;

    const XMLElement* screen = root->FirstChildElement("screen");
    if (!screen) {
        error_ = "Nenhuma tela <screen> encontrada";
        return false;
    }
    return parse_element(screen, output, 0);
}

// Registra <template name="..."> do arquivo e dos <include src="..."/>.
bool XmlParser::collect_templates(const XMLElement* root, const std::string& base_dir, int depth) {
    if (depth > 4) {
        error_ = "Includes aninhados demais";
        return false;
    }
    for (const XMLElement* inc = root->FirstChildElement("include"); inc;
         inc = inc->NextSiblingElement("include")) {
        const char* src = inc->Attribute("src");
        if (!src) continue;
        const std::string path = (std::filesystem::path(base_dir) / src).string();
        auto doc = std::make_unique<tinyxml2::XMLDocument>();
        if (doc->LoadFile(path.c_str()) != tinyxml2::XML_SUCCESS) {
            error_ = "Não foi possível carregar include: " + path;
            return false;
        }
        files_.push_back(path);
        const XMLElement* inc_root = doc->RootElement();
        docs_.push_back(std::move(doc));
        if (inc_root && !collect_templates(inc_root, std::filesystem::path(path).parent_path().string(),
                                           depth + 1))
            return false;
    }
    if (const XMLElement* list = root->FirstChildElement("templates")) {
        for (const XMLElement* t = list->FirstChildElement("template"); t;
             t = t->NextSiblingElement("template")) {
            if (const char* name = t->Attribute("name")) {
                // O elemento do template e o seu primeiro filho.
                if (const XMLElement* body = t->FirstChildElement()) templates_[name] = body;
            }
        }
    }
    return true;
}

bool XmlParser::parse_element(const void* raw, Node& output, int depth) {
    if (depth > 32) {
        error_ = "Limite de profundidade XML excedido";
        return false;
    }

    const auto* element = static_cast<const XMLElement*>(raw);
    if (!element) return false;

    // <use template="nome" atributos...> = copia do template com atributos sobrescritos.
    if (std::string(element->Name()) == "use") {
        const char* name = element->Attribute("template");
        auto it = name ? templates_.find(name) : templates_.end();
        if (it == templates_.end()) {
            error_ = std::string("Template não encontrado: ") + (name ? name : "(sem nome)");
            return false;
        }
        auto* clone = it->second->DeepClone(scratch_.get())->ToElement();
        for (const auto* a = element->FirstAttribute(); a; a = a->Next()) {
            if (std::string(a->Name()) != "template") clone->SetAttribute(a->Name(), a->Value());
        }
        for (const XMLElement* c = element->FirstChildElement(); c; c = c->NextSiblingElement())
            clone->InsertEndChild(c->DeepClone(scratch_.get()));
        return parse_element(clone, output, depth + 1);
    }

    output = Node{};
    output.type = element_type(element->Name());
    if (output.type == ElementType::Unknown) {
        error_ = std::string("Elemento não suportado: ") + element->Name();
        return false;
    }

    output.id = attribute(element, "id");
    output.text = attribute(element, "text");
    output.source = attribute(element, "src");
    output.anchor = attribute(element, "anchor", "top-left");
    output.align = attribute(element, "align", "left");
    output.layout = attribute(element, "layout");
    output.action = attribute(element, "action");
    output.options = attribute(element, "options");
    output.on_select = attribute(element, "on_select");
    output.bind = attribute(element, "bind");
    output.show_if = attribute(element, "show_if");

    output.x = dimension(element, "x");
    output.y = dimension(element, "y");
    output.width = dimension(element, "width");
    output.height = dimension(element, "height");

    output.radius = number(element, "radius");
    output.blur = number(element, "blur");
    output.spacing = number(element, "spacing");
    output.font_size = number(element, "size", 24.f);
    output.opacity = number(element, "opacity", 1.f);
    output.border = number(element, "border");
    output.shadow = number(element, "shadow");
    output.dim = number(element, "dim");
    output.focus_scale = number(element, "focus_scale", 1.f);
    output.scroll_anchor = number(element, "scroll_anchor", 0.5f);
    output.item_w = number(element, "item_width");
    output.item_h = number(element, "item_height");
    output.columns = std::max(1, static_cast<int>(number(element, "columns", 1.f)));

    output.bold = boolean(element, "bold", false);
    output.visible = boolean(element, "visible", true);
    output.fit = boolean(element, "fit", false);
    output.text_shadow = boolean(element, "text_shadow", false);
    output.cover = boolean(element, "cover", true);
    output.tabs = boolean(element, "tabs", false);

    output.background = color(attribute(element, "background"), {0, 0, 0, 0});
    output.color = color(attribute(element, "color"), {255, 255, 255, 255});
    output.gradient_to = color(attribute(element, "gradient_to"), {0, 0, 0, 0});
    output.border_color = color(attribute(element, "border_color"), {255, 255, 255, 60});
    output.focus_color = color(attribute(element, "focus_color"), {246, 249, 255, 255});
    output.focus_background = color(attribute(element, "focus_background"), {0, 0, 0, 0});
    output.active_background = color(attribute(element, "active_background"), {0, 0, 0, 0});

    for (const auto* attr = element->FirstAttribute(); attr; attr = attr->Next())
        output.attributes[attr->Name()] = attr->Value();

    for (const XMLElement* child = element->FirstChildElement(); child;
         child = child->NextSiblingElement()) {
        Node node;
        if (!parse_element(child, node, depth + 1)) return false;
        output.children.push_back(std::move(node));
    }
    return true;
}

}  // namespace burpos::layout
