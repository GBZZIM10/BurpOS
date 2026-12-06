#pragma once
// widgets.hpp - helpers visuais compartilhados entre as telas.

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

#include "renderer.hpp"
#include "ui.hpp"

namespace uiw {

using ui::Anchor;
using ui::Color;

inline constexpr Color kText{240, 244, 255, 255};
inline constexpr Color kDim{160, 170, 195, 255};
inline constexpr Color kAccent{90, 170, 255, 255};
inline constexpr Color kPanel{255, 255, 255, 26};
inline constexpr Color kInk{12, 16, 34, 255};

inline float smooth(float t) {
    t = std::clamp(t, 0.f, 1.f);
    return t * t * (3.f - 2.f * t);
}

inline std::string num(double v, int d = 1) {
    char b[48];
    std::snprintf(b, sizeof b, "%.*f", d, v);
    return b;
}

inline std::string inum(long long v) { return std::to_string(v); }

inline Color avatar_color(int i) {
    static constexpr Color c[] = {
        {70, 130, 255, 255}, {230, 90, 120, 255}, {80, 200, 150, 255},
        {240, 170, 60, 255}, {160, 100, 230, 255}, {60, 190, 220, 255}};
    return c[((i % 6) + 6) % 6];
}

inline std::string initial_of(const std::string& s) {
    if (s.empty()) return "?";
    size_t n = 1;
    while (n < s.size() && (static_cast<unsigned char>(s[n]) & 0xC0) == 0x80) ++n;
    std::string r = s.substr(0, n);
    if (n == 1) r[0] = static_cast<char>(std::toupper(static_cast<unsigned char>(r[0])));
    return r;
}

inline void bar(Renderer& r, float x, float y, float w, float h, float pct, Color c) {
    pct = std::clamp(pct, 0.f, 100.f) / 100.f;
    r.rrect(x, y, w, h, h / 2, Color{255, 255, 255, 30});
    if (pct > 0.f) r.rrect(x, y, std::max(1.f, w * pct), h, h / 2, c);
}

inline float fit_scale(Renderer& r, const std::string& text, float size, bool bold, float max_width) {
    const float measured = r.text_width(text, size, bold);
    if (measured <= 0.f || max_width <= 0.f) return 1.f;
    return std::min(1.f, max_width / measured);
}

// Texto com sombra suave (legivel sobre imagens de fundo)
inline void text_s(Renderer& r, const std::string& s, float size, Color c, float x, float y,
                   Anchor a = Anchor::TL, bool bold = false, float scale = 1.f) {
    if (c.a == 0) return;
    r.text(s, size, Color{0, 0, 0, static_cast<uint8_t>(c.a * 0.55f)}, x + 2.f, y + 3.f, a, bold, scale);
    r.text(s, size, c, x, y, a, bold, scale);
}

inline std::vector<std::string> wrap_text(Renderer& r, const std::string& s, float size, float max_w,
                                          size_t max_lines) {
    std::vector<std::string> lines;
    std::string cur;
    size_t i = 0;
    while (i < s.size()) {
        size_t j = s.find(' ', i);
        if (j == std::string::npos) j = s.size();
        std::string word = s.substr(i, j - i);
        i = j + 1;
        if (word.empty()) continue;
        std::string t = cur.empty() ? word : cur + " " + word;
        if (cur.empty() || r.text_width(t, size) <= max_w) {
            cur = t;
        } else {
            lines.push_back(cur);
            cur = word;
        }
    }
    if (!cur.empty()) lines.push_back(cur);
    if (lines.size() > max_lines) {
        lines.resize(max_lines);
        lines.back() += "…";
    }
    return lines;
}

// ---- glifos do controle (desenhados com primitivas, sem assets) ----
enum class Glyph { Cross, Circle, Square, Triangle, Options, Shoulder, Guide };

inline void glyph(Renderer& r, Glyph g, float cx, float cy, float rad = 15.f) {
    static constexpr Color ring{255, 255, 255, 235};
    r.circle(cx, cy, rad, Color{255, 255, 255, 34});
    r.rrect_outline(cx - rad, cy - rad, rad * 2.f, rad * 2.f, rad, 1.4f, Color{255, 255, 255, 120});
    const float s = rad * 0.42f;
    switch (g) {
        case Glyph::Cross: {
            const Color c{120, 175, 255, 255};
            r.ribbon({{cx - s, cy - s}, {cx, cy}, {cx + s, cy + s}}, 3.4f, c);
            r.ribbon({{cx + s, cy - s}, {cx, cy}, {cx - s, cy + s}}, 3.4f, c);
            break;
        }
        case Glyph::Circle:
            r.rrect_outline(cx - s, cy - s, s * 2.f, s * 2.f, s, 2.2f, Color{255, 120, 130, 255});
            break;
        case Glyph::Square:
            r.rrect_outline(cx - s, cy - s, s * 2.f, s * 2.f, 2.f, 2.2f, Color{245, 150, 215, 255});
            break;
        case Glyph::Triangle: {
            const Color c{110, 225, 160, 255};
            r.ribbon({{cx, cy - s * 1.15f}, {cx + s * 1.1f, cy + s * 0.85f}, {cx - s * 1.1f, cy + s * 0.85f}, {cx, cy - s * 1.15f}}, 3.f, c);
            break;
        }
        case Glyph::Options:
            for (int i = -1; i <= 1; ++i) r.rrect(cx - s, cy + static_cast<float>(i) * s * 0.7f - 1.f, s * 2.f, 2.4f, 1.2f, ring);
            break;
        case Glyph::Shoulder:
            r.rrect(cx - s * 1.1f, cy - s * 0.55f, s * 2.2f, s * 1.1f, 3.f, ring);
            break;
        case Glyph::Guide:
            r.circle(cx, cy, s * 1.1f, ring);
            break;
    }
}

struct HintItem { Glyph glyph; std::string label; };

// Barra de dicas no canto inferior direito (estilo PS5): [glifo] Rotulo
inline void hints(Renderer& r, const std::vector<HintItem>& items, float right_margin = 56.f) {
    const float y = r.height() - 44.f;
    float x = r.width() - right_margin;
    for (auto it = items.rbegin(); it != items.rend(); ++it) {
        const float tw = r.text_width(it->label, 20.f);
        x -= tw;
        r.text(it->label, 20.f, Color{225, 232, 245, 235}, x, y, Anchor::ML);
        x -= 24.f;
        glyph(r, it->glyph, x, y);
        x -= 34.f;
    }
}

inline void hint(Renderer& r, const std::string& s) {
    r.text(s, 24, kDim, r.width() * 0.5f, r.height() - 56.f, Anchor::MC, false,
           fit_scale(r, s, 24, false, r.width() - 96.f));
}

}  // namespace uiw