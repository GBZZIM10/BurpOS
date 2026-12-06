#include "interface/layout/layout_engine.hpp"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <string>

#include "interface/widgets.hpp"

namespace burpos::layout {

namespace {

using ui::Color;

void anchor_fraction(const std::string& a, float& ax, float& ay) {
    ax = 0.f;
    ay = 0.f;
    if (a == "top-center" || a == "top") ax = 0.5f;
    else if (a == "top-right" || a == "right") ax = 1.f;
    else if (a == "center-left") ay = 0.5f;
    else if (a == "center") ax = ay = 0.5f;
    else if (a == "center-right") { ax = 1.f; ay = 0.5f; }
    else if (a == "bottom-left" || a == "bottom") ay = 1.f;
    else if (a == "bottom-center") { ax = 0.5f; ay = 1.f; }
    else if (a == "bottom-right") ax = ay = 1.f;
}

Color with_opacity(Color c, float a) { return ui::fade(c, a); }

float luminance(Color c) { return 0.299f * c.r + 0.587f * c.g + 0.114f * c.b; }

float attr_float(const Node& n, const char* name, float fallback) {
    auto it = n.attributes.find(name);
    return it == n.attributes.end() ? fallback : static_cast<float>(std::atof(it->second.c_str()));
}

}  // namespace

// ------------------------------------------------------------ dados/binding ----

std::string LayoutEngine::group_key(const Node& n) { return n.bind.empty() ? n.id : n.bind; }

std::string LayoutEngine::expand(const std::string& text, const DataModel& model, const Fields* row,
                                 const FocusView* view) {
    if (text.find('{') == std::string::npos) return text;
    std::string out;
    size_t i = 0;
    while (i < text.size()) {
        if (text[i] != '{') { out += text[i++]; continue; }
        const size_t end = text.find('}', i);
        if (end == std::string::npos) { out += text.substr(i); break; }
        const std::string token = text.substr(i + 1, end - i - 1);
        i = end + 1;
        if (!token.empty() && token[0] == '@') {  // {@dataset.campo}
            const auto dot = token.rfind('.');  // datasets tem ponto no nome: {@library.items.art}
            if (dot == std::string::npos) continue;
            const std::string set = token.substr(1, dot - 1), field = token.substr(dot + 1);
            const auto* rows = model.rows(set);
            if (!rows || rows->empty()) continue;
            int idx = 0;
            if (view) {
                auto it = view->index.find(set);
                if (it != view->index.end()) idx = it->second;
            }
            idx = std::clamp(idx, 0, static_cast<int>(rows->size()) - 1);
            auto f = (*rows)[static_cast<size_t>(idx)].find(field);
            if (f != (*rows)[static_cast<size_t>(idx)].end()) out += f->second;
        } else if (row && row->count(token)) {
            out += row->at(token);
        } else {
            out += model.var(token);
        }
    }
    return out;
}

bool LayoutEngine::truthy(const std::string& expr, const DataModel& model, const Fields* row,
                          const FocusView* view) {
    if (expr.empty()) return true;
    bool negate = false;
    std::string e = expr;
    if (e[0] == '!') { negate = true; e.erase(0, 1); }
    std::string value;
    if (e.find('{') != std::string::npos) value = expand(e, model, row, view);
    else if (row && row->count(e)) value = row->at(e);
    else value = model.var(e);
    const bool t = !(value.empty() || value == "0" || value == "false");
    return negate ? !t : t;
}

bool LayoutEngine::eligible(const Node& n, const Ctx& c) {
    return n.visible && truthy(n.show_if, *c.model, c.row, c.view);
}

// -------------------------------------------------------------- grupos ----

void LayoutEngine::collect_groups(const Node& n, const DataModel& model, std::vector<Group>& out) {
    if (!n.visible || !truthy(n.show_if, model, nullptr, nullptr)) return;
    switch (n.type) {
        case ElementType::Navigation: {
            Group g;
            g.node = &n;
            g.key = group_key(n);
            for (const Node& c : n.children)
                if (c.type == ElementType::Button && c.visible && truthy(c.show_if, model, nullptr, nullptr))
                    ++g.count;
            if (g.count > 0 && !g.key.empty()) out.push_back(g);
            return;
        }
        case ElementType::Carousel:
        case ElementType::List:
        case ElementType::Grid: {
            Group g;
            g.node = &n;
            g.key = group_key(n);
            g.count = static_cast<int>(model.count(n.bind));
            g.vertical = n.type == ElementType::List;
            g.grid = n.type == ElementType::Grid;
            g.columns = n.columns;
            if (g.count > 0 && !g.key.empty()) out.push_back(g);
            return;
        }
        case ElementType::Button:
            if (!n.action.empty() && !n.id.empty()) {
                Group g;
                g.node = &n;
                g.key = n.id;
                g.count = 1;
                out.push_back(g);
            }
            return;
        default:
            break;
    }
    for (const Node& c : n.children) collect_groups(c, model, out);
}

std::string LayoutEngine::item_command(const Group& g, int index, const DataModel& model, int kind) {
    const Node& n = *g.node;
    if (n.type == ElementType::Navigation) {
        int i = 0;
        for (const Node& c : n.children) {
            if (c.type != ElementType::Button || !c.visible || !truthy(c.show_if, model, nullptr, nullptr))
                continue;
            if (i++ != index) continue;
            const std::string& cmd = kind == 0 ? c.action : kind == 1 ? c.options : c.on_select;
            return expand(cmd, model, nullptr, nullptr);
        }
        return {};
    }
    if (n.type == ElementType::Button) return kind == 0 ? n.action : kind == 1 ? n.options : std::string{};
    const auto* rows = model.rows(n.bind);
    if (!rows || index < 0 || index >= static_cast<int>(rows->size())) return {};
    const std::string& cmd = kind == 0 ? n.action : kind == 1 ? n.options : n.on_select;
    return expand(cmd, model, &(*rows)[static_cast<size_t>(index)], nullptr);
}

// ------------------------------------------------------------- geometria ----

float LayoutEngine::resolve(const Dimension& d, float parent, float k) {
    return d.percent ? parent * d.value / 100.f : d.value * k;
}

LayoutEngine::Rect LayoutEngine::box_of(Renderer& r, const Node& n, const Rect& parent,
                                        const Ctx& c) const {
    float w = parent.w, h = parent.h;
    if (n.width.specified && !n.width.automatic) {
        w = resolve(n.width, parent.w, c.k);
    } else if (n.type == ElementType::Text) {
        w = r.text_width(expand(n.text, *c.model, c.row, c.view), n.font_size * c.k, n.bold);
    } else if (n.type == ElementType::Button) {
        w = n.text.empty() ? 160.f * c.k
                           : r.text_width(expand(n.text, *c.model, c.row, c.view), n.font_size * c.k, n.bold) +
                                 48.f * c.k;
    }
    if (n.height.specified && !n.height.automatic) {
        h = resolve(n.height, parent.h, c.k);
    } else if (n.type == ElementType::Text) {
        h = n.font_size * c.k * 1.3f;
    } else if (n.type == ElementType::Button) {
        h = 56.f * c.k;
    }

    float ax, ay;
    anchor_fraction(n.anchor, ax, ay);
    Rect b;
    b.w = w;
    b.h = h;
    b.x = parent.x + ax * (parent.w - w) + resolve(n.x, parent.w, c.k);
    b.y = parent.y + ay * (parent.h - h) + resolve(n.y, parent.h, c.k);
    return b;
}

// ----------------------------------------------------------- renderizacao ----

void LayoutEngine::render(Renderer& renderer, const Node& root) {
    static DataModel empty_model;
    static FocusView empty_view;
    render(renderer, root, empty_model, empty_view);
}

void LayoutEngine::render(Renderer& renderer, const Node& root, const DataModel& model, FocusView& view) {
    Ctx c;
    c.model = &model;
    c.view = &view;
    Rect screen{0.f, 0.f, renderer.width(), renderer.height()};
    draw_node(renderer, root, screen, c);
}

void LayoutEngine::draw_children(Renderer& r, const Node& n, const Rect& bounds, const Ctx& c) {
    const bool row = n.layout == "row" || n.type == ElementType::Navigation;
    const bool column = n.layout == "column";
    const bool flow = row || column;
    const float gap = n.spacing * c.k;

    // Alinhamento do conjunto no eixo principal (align = center | right).
    float start = 0.f;
    if (flow && (n.align == "center" || n.align == "right")) {
        float total = 0.f;
        int count = 0;
        for (const Node& ch : n.children) {
            if (!eligible(ch, c)) continue;
            const Rect cb = box_of(r, ch, bounds, c);
            total += row ? cb.w : cb.h;
            ++count;
        }
        if (count > 1) total += gap * static_cast<float>(count - 1);
        const float room = (row ? bounds.w : bounds.h) - total;
        start = n.align == "center" ? room * 0.5f : room;
    }

    const std::string key = group_key(n);
    int sel = 0;
    bool focused = false;
    if (n.type == ElementType::Navigation && c.view) {
        auto it = c.view->index.find(key);
        sel = it == c.view->index.end() ? 0 : it->second;
        focused = c.view->focused == key;
        c.view->boxes[key] = {bounds.x, bounds.y, bounds.w, bounds.h};
    }

    float cursor = start;
    int item = 0;
    for (const Node& ch : n.children) {
        if (!eligible(ch, c)) continue;
        Rect cb = box_of(r, ch, bounds, c);
        if (row) cb.x += cursor;
        else if (column) cb.y += cursor;
        if (flow) cursor += (row ? cb.w : cb.h) + gap;

        Ctx cc = c;
        cc.alpha = c.alpha * n.opacity;
        if (n.type == ElementType::Navigation && ch.type == ElementType::Button) {
            cc.state = item == sel ? (focused ? 2 : 1) : 0;
            ++item;
        } else {
            cc.state = 0;
        }
        draw_node(r, ch, cb, cc);
    }
}

void LayoutEngine::draw_button(Renderer& r, const Node& n, const Rect& b, const Ctx& c) {
    int state = c.state;
    // Botao avulso com action: o foco vem do FocusView.
    if (state == 0 && !n.action.empty() && c.view && c.view->focused == n.id && !n.id.empty()) state = 2;

    Color bg = n.background;
    if (state == 2) bg = n.focus_background.a ? n.focus_background : Color{235, 242, 252, 245};
    else if (state == 1 && n.active_background.a) bg = n.active_background;

    if (n.shadow > 0.f && state == 2)
        r.shadow(b.x, b.y, b.w, b.h, n.radius * c.k, n.shadow * c.k, with_opacity(Color{0, 0, 0, 120}, c.alpha), 6.f);
    if (bg.a > 0) r.rrect(b.x, b.y, b.w, b.h, n.radius * c.k, with_opacity(bg, c.alpha * n.opacity));
    if (n.border > 0.f)
        r.rrect_outline(b.x, b.y, b.w, b.h, n.radius * c.k, n.border,
                        with_opacity(state == 2 ? n.focus_color : n.border_color, c.alpha));

    Color text = n.color;
    if (state == 2 && n.focus_background.a == 0) text = Color{25, 34, 48, 255};
    else if (state == 2 && luminance(n.focus_background) > 140.f) text = Color{25, 34, 48, 255};
    const std::string label = expand(n.text, *c.model, c.row, c.view);
    if (!label.empty())
        r.text(label, n.font_size * c.k, with_opacity(text, c.alpha * n.opacity), b.x + b.w * 0.5f,
               b.y + b.h * 0.5f, ui::Anchor::MC, n.bold || state == 2,
               uiw::fit_scale(r, label, n.font_size * c.k, n.bold, b.w - 16.f * c.k));
    Ctx cc = c;
    cc.state = 0;
    draw_children(r, n, b, cc);
}

void LayoutEngine::draw_node(Renderer& r, const Node& n, const Rect& b, const Ctx& c) {
    const float alpha = c.alpha * n.opacity;
    const float radius = n.radius * c.k;

    switch (n.type) {
        case ElementType::Screen: {
            if (n.background.a > 0) {
                if (n.gradient_to.a > 0) r.gradient(b.x, b.y, b.w, b.h, n.background, n.gradient_to);
                else r.clear(n.background);
            }
            draw_children(r, n, b, c);
            break;
        }

        case ElementType::Panel: {
            if (n.shadow > 0.f && n.background.a > 0)
                r.shadow(b.x, b.y, b.w, b.h, radius, n.shadow * c.k, with_opacity(Color{0, 0, 0, 130}, alpha), 8.f);

            Color bg = n.background;
            if (c.state == 2 && n.focus_background.a) bg = n.focus_background;
            else if (c.state == 1 && n.active_background.a) bg = n.active_background;

            if (n.blur > 0.f && r.blur_enabled()) {
                r.glass(b.x, b.y, b.w, b.h, radius, bg, alpha, n.border > 0.f);
            } else if (bg.a > 0) {
                if (n.gradient_to.a > 0) r.gradient(b.x, b.y, b.w, b.h, with_opacity(bg, alpha),
                                                    with_opacity(n.gradient_to, alpha));
                else if (radius > 0.f) r.rrect(b.x, b.y, b.w, b.h, radius, with_opacity(bg, alpha));
                else r.rect(b.x, b.y, b.w, b.h, with_opacity(bg, alpha));
            }
            if (n.border > 0.f && !(n.blur > 0.f && r.blur_enabled()))
                r.rrect_outline(b.x, b.y, b.w, b.h, radius, n.border, with_opacity(n.border_color, alpha));

            const bool clipped = n.attributes.count("clip") && n.attributes.at("clip") == "true";
            if (clipped) r.clip(b.x, b.y, b.w, b.h);
            Ctx cc = c;
            cc.state = 0;
            draw_children(r, n, b, cc);
            if (clipped) r.unclip();
            break;
        }

        case ElementType::Text: {
            const std::string text = expand(n.text, *c.model, c.row, c.view);
            if (text.empty()) break;
            const float size = n.font_size * c.k;
            const float scale = n.fit ? uiw::fit_scale(r, text, size, n.bold, b.w) : 1.f;
            const Color col = with_opacity(n.color, alpha);
            float tx = b.x;
            ui::Anchor anchor = ui::Anchor::ML;
            if (n.align == "center") { tx = b.x + b.w * 0.5f; anchor = ui::Anchor::MC; }
            else if (n.align == "right") { tx = b.x + b.w; anchor = ui::Anchor::MR; }
            const float ty = b.y + b.h * 0.5f;
            if (n.text_shadow) uiw::text_s(r, text, size, col, tx, ty, anchor, n.bold, scale);
            else r.text(text, size, col, tx, ty, anchor, n.bold, scale);
            break;
        }

        case ElementType::Button:
            draw_button(r, n, b, c);
            break;

        case ElementType::Image: {
            const std::string src = expand(n.source, *c.model, c.row, c.view);
            const Image* img = src.empty() ? nullptr : r.load_image(src);
            if (img && img->tex) {
                r.image(img, b.x, b.y, b.w, b.h, radius, alpha, n.dim, n.cover);
            } else if (n.background.a > 0) {
                if (radius > 0.f) r.rrect(b.x, b.y, b.w, b.h, radius, with_opacity(n.background, alpha));
                else r.rect(b.x, b.y, b.w, b.h, with_opacity(n.background, alpha));
            }
            break;
        }

        case ElementType::Navigation: {
            if (n.background.a > 0) {
                if (n.blur > 0.f && r.blur_enabled()) r.glass(b.x, b.y, b.w, b.h, radius, n.background, alpha, false);
                else r.rrect(b.x, b.y, b.w, b.h, radius, with_opacity(n.background, alpha));
            }
            draw_children(r, n, b, c);
            break;
        }

        case ElementType::Grid:
        case ElementType::List:
        case ElementType::Carousel:
            draw_collection(r, n, b, c);
            break;

        default:
            break;
    }
}

void LayoutEngine::draw_collection(Renderer& r, const Node& n, const Rect& b, const Ctx& c) {
    if (n.children.empty() || !c.view) return;
    const auto* rows = c.model->rows(n.bind);
    if (!rows || rows->empty()) return;

    FocusView& view = *c.view;
    const std::string key = group_key(n);
    const int count = static_cast<int>(rows->size());
    const int idx = std::clamp(view.index.count(key) ? view.index[key] : 0, 0, count - 1);
    const bool focused = view.focused == key;
    view.boxes[key] = {b.x, b.y, b.w, b.h};

    const float k = c.k;
    const float iw = n.item_w > 0.f ? n.item_w * k : (n.type == ElementType::List ? b.w : 160.f * k);
    const float ih = (n.item_h > 0.f ? n.item_h : 160.f) * k;
    const float gap = n.spacing * k;
    const bool horizontal = n.type == ElementType::Carousel;
    const bool grid = n.type == ElementType::Grid;
    const int cols = grid ? std::max(1, n.columns) : 1;

    float scroll = view.scroll.count(key) ? view.scroll[key] : static_cast<float>(horizontal ? idx : 0);
    if (!view.scroll.count(key)) view.scroll[key] = scroll;

    if (horizontal) view.visible[key] = std::max(1, static_cast<int>((b.w + gap) / (iw + gap)));
    else if (grid) view.visible[key] = std::max(1, static_cast<int>((b.h + gap) / (ih + gap)));
    else view.visible[key] = std::max(1, static_cast<int>((b.h + gap) / (ih + gap)));

    const Node& tpl = n.children.front();
    const float unselected_opacity = attr_float(n, "unselected_opacity", 1.f);

    // Itens ampliados/sombras precisam de folga na direcao transversal.
    // (o contorno de foco sai 5 px do item: dar folga evita que ele seja cortado)
    const float padx = 10.f * k, pady = (horizontal ? 48.f : 10.f) * k;
    r.clip(b.x - padx, b.y - pady, b.w + padx * 2.f, b.h + pady * 2.f);

    for (int i = 0; i < count; ++i) {
        float x, y;
        if (horizontal) {
            const float center = b.x + b.w * n.scroll_anchor;
            x = center + (static_cast<float>(i) - scroll) * (iw + gap) - iw * 0.5f;
            y = b.y + (b.h - ih) * 0.5f;
            if (x > b.x + b.w + iw || x < b.x - iw * 2.f) continue;
        } else {
            const int rowi = i / cols, col = i % cols;
            x = b.x + static_cast<float>(col) * (iw + gap);
            y = b.y + (static_cast<float>(rowi) - scroll) * (ih + gap);
            if (y > b.y + b.h + ih || y < b.y - ih * 2.f) continue;
            if (!grid && n.item_w <= 0.f) x = b.x;
        }

        const bool selected = i == idx;
        float s = 1.f;
        if (n.focus_scale != 1.f) {
            const float dist = horizontal ? std::fabs(static_cast<float>(i) - scroll)
                                          : (selected ? 0.f : 1.f);
            s = ui::lerpf(n.focus_scale, 1.f, ui::clamp01(dist));
        }
        const float w = iw * s, h = ih * s;
        const Rect item{x + (iw - w) * 0.5f, y + (ih - h) * 0.5f, w, h};

        Ctx cc = c;
        cc.row = &(*rows)[static_cast<size_t>(i)];
        cc.k = k * s;
        cc.state = selected ? (focused ? 2 : 1) : 0;
        cc.alpha = c.alpha * n.opacity * (selected ? 1.f : unselected_opacity);

        const bool glow = !(n.attributes.count("glow") && n.attributes.at("glow") == "false");
        if (selected && focused && glow) {
            r.glow(item.x + item.w * 0.5f, item.y + item.h * 0.5f, std::max(item.w, item.h) * 0.8f,
                   with_opacity(n.focus_color, 0.16f * c.alpha));
        }
        draw_node(r, tpl, item, cc);
        if (selected && focused) {
            const float t = 0.75f + 0.25f * std::sin(view.time * 4.f);  // pulso discreto
            r.rrect_outline(item.x - 9.f * k, item.y - 9.f * k, item.w + 18.f * k, item.h + 18.f * k,
                            tpl.radius * cc.k + 9.f * k, 1.6f * k, with_opacity(n.focus_color, c.alpha * 0.28f * t));
            r.rrect_outline(item.x - 5.f * k, item.y - 5.f * k, item.w + 10.f * k, item.h + 10.f * k,
                            tpl.radius * cc.k + 5.f * k, 3.2f * k, with_opacity(n.focus_color, c.alpha * t));
        }
    }
    r.unclip();
}

}  // namespace burpos::layout
