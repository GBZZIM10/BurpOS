#include "renderer.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>

using namespace ui;

namespace {

bool file_exists(const std::string& p) {
    FILE* f = std::fopen(p.c_str(), "rb");
    if (!f) return false;
    std::fclose(f);
    return true;
}

struct FontPair {
    const char* regular;
    const char* bold;
};

const FontPair kFonts[] = {
    {"assets/fonts/font.ttf", "assets/fonts/font-bold.ttf"},
    {"/usr/local/share/fonts/dejavu/DejaVuSans.ttf", "/usr/local/share/fonts/dejavu/DejaVuSans-Bold.ttf"},
    {"/usr/local/share/fonts/DejaVu/DejaVuSans.ttf", "/usr/local/share/fonts/DejaVu/DejaVuSans-Bold.ttf"},
    {"/usr/local/share/fonts/noto/NotoSans-Regular.ttf", "/usr/local/share/fonts/noto/NotoSans-Bold.ttf"},
    {"/usr/share/fonts/TTF/DejaVuSans.ttf", "/usr/share/fonts/TTF/DejaVuSans-Bold.ttf"},
    {"/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf", "/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf"},
};

}

// Fontes monoespacadas procuradas (Windows e FreeBSD); sem elas usa a fonte normal.
static const char* const kMonoFonts[] = {
    "assets/fonts/font-mono.ttf",
    "C:/Windows/Fonts/consola.ttf",
    "C:/Windows/Fonts/lucon.ttf",
    "/usr/local/share/fonts/dejavu/DejaVuSansMono.ttf",
    "/usr/local/share/fonts/DejaVu/DejaVuSansMono.ttf",
    "/usr/local/share/fonts/noto/NotoSansMono-Regular.ttf",
    "/usr/share/fonts/TTF/DejaVuSansMono.ttf",
    "/usr/share/fonts/truetype/dejavu/DejaVuSansMono.ttf",
};

bool Renderer::init() {
    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_GAMECONTROLLER | SDL_INIT_EVENTS) != 0) {
        std::fprintf(stderr, "SDL_Init: %s\n", SDL_GetError());
        return false;
    }
    if (TTF_Init() != 0) {
        std::fprintf(stderr, "TTF_Init: %s\n", TTF_GetError());
        SDL_Quit();
        return false;
    }

    SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "1");
    SDL_SetHint(SDL_HINT_RENDER_VSYNC, "1");

    window_ = SDL_CreateWindow(
        "BurpOS",
        SDL_WINDOWPOS_CENTERED,
        SDL_WINDOWPOS_CENTERED,
        800,
        600,
        SDL_WINDOW_FULLSCREEN_DESKTOP
    );
    if (!window_) {
        std::fprintf(stderr, "SDL_CreateWindow: %s\n", SDL_GetError());
        TTF_Quit();
        SDL_Quit();
        return false;
    }

    ren_ = SDL_CreateRenderer(window_, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC | SDL_RENDERER_TARGETTEXTURE);
    if (!ren_) ren_ = SDL_CreateRenderer(window_, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_TARGETTEXTURE);
    if (!ren_) ren_ = SDL_CreateRenderer(window_, -1, SDL_RENDERER_SOFTWARE);
    if (!ren_) {
        std::fprintf(stderr, "SDL_CreateRenderer: %s\n", SDL_GetError());
        SDL_DestroyWindow(window_);
        window_ = nullptr;
        TTF_Quit();
        SDL_Quit();
        return false;
    }

    SDL_SetRenderDrawBlendMode(ren_, SDL_BLENDMODE_BLEND);
    SDL_ShowCursor(SDL_DISABLE);
    SDL_AddEventWatch(&Renderer::on_window_event, this);

    if (const char* env = std::getenv("BURPOS_FONT")) {
        if (file_exists(env)) font_regular_ = env;
    }
    if (font_regular_.empty()) {
        for (const auto& f : kFonts) {
            if (file_exists(f.regular)) {
                font_regular_ = f.regular;
                if (file_exists(f.bold)) font_bold_ = f.bold;
                break;
            }
        }
    }
    if (font_regular_.empty()) {
        std::fprintf(stderr, "Nenhuma fonte TTF encontrada. Defina BURPOS_FONT=/caminho/fonte.ttf\n");
        shutdown();
        return false;
    }

    for (const char* p : kMonoFonts) {
        if (file_exists(p)) { font_mono_path_ = p; break; }
    }
    if (font_mono_path_.empty()) font_mono_path_ = font_regular_;

    mask_mode_ = SDL_ComposeCustomBlendMode(
        SDL_BLENDFACTOR_ZERO,
        SDL_BLENDFACTOR_ONE,
        SDL_BLENDOPERATION_ADD,
        SDL_BLENDFACTOR_ZERO,
        SDL_BLENDFACTOR_SRC_ALPHA,
        SDL_BLENDOPERATION_ADD
    );
    if (SDL_Texture* t = SDL_CreateTexture(ren_, SDL_PIXELFORMAT_RGBA8888, SDL_TEXTUREACCESS_TARGET, 4, 4)) {
        custom_blend_ok_ = SDL_SetTextureBlendMode(t, mask_mode_) == 0;
        SDL_DestroyTexture(t);
    }

    {
        const int N = 256;
        SDL_Surface* s = SDL_CreateRGBSurfaceWithFormat(0, N, N, 32, SDL_PIXELFORMAT_RGBA32);
        if (s) {
            for (int y = 0; y < N; ++y) {
                auto* row = static_cast<uint8_t*>(s->pixels) + y * s->pitch;
                for (int x = 0; x < N; ++x) {
                    float dx = (x + 0.5f - N / 2) / (N / 2);
                    float dy = (y + 0.5f - N / 2) / (N / 2);
                    float d = std::clamp(std::sqrt(dx * dx + dy * dy), 0.f, 1.f);
                    float a = (1.f - d) * (1.f - d);
                    row[x * 4 + 0] = row[x * 4 + 1] = row[x * 4 + 2] = 255;
                    row[x * 4 + 3] = static_cast<uint8_t>(a * 255.f);
                }
            }
            glow_tex_ = SDL_CreateTextureFromSurface(ren_, s);
            SDL_FreeSurface(s);
            if (glow_tex_) SDL_SetTextureBlendMode(glow_tex_, SDL_BLENDMODE_ADD);
        }
    }

    recreate_targets();
    return true;
}

void Renderer::destroy_targets() {
    for (SDL_Texture** t : {&scene_, &half_, &quarter_, &eighth_a_, &eighth_b_, &blur_full_, &scratch_}) {
        if (*t) SDL_DestroyTexture(*t);
        *t = nullptr;
    }
}

SDL_Texture* Renderer::make_target(int w, int h) {
    return SDL_CreateTexture(ren_, SDL_PIXELFORMAT_RGBA8888, SDL_TEXTUREACCESS_TARGET,
                             std::max(1, w), std::max(1, h));
}

void Renderer::recreate_targets() {
    if (!ren_) return;
    SDL_SetRenderTarget(ren_, nullptr);
    destroy_targets();
    if (SDL_GetRendererOutputSize(ren_, &ow_, &oh_) != 0 || ow_ <= 0 || oh_ <= 0) {
        std::fprintf(stderr, "SDL_GetRendererOutputSize: %s\n", SDL_GetError());
        blur_ok_ = false;
        return;
    }

    constexpr float logical_w = 1440.f;
    constexpr float logical_h = 900.f;
    s_ = std::min(ow_ / logical_w, oh_ / logical_h);
    offset_x_ = (ow_ - logical_w * s_) * 0.5f;
    offset_y_ = (oh_ - logical_h * s_) * 0.5f;

    scene_ = make_target(ow_, oh_);
    half_ = make_target(ow_ / 2, oh_ / 2);
    quarter_ = make_target(ow_ / 4, oh_ / 4);
    eighth_a_ = make_target(ow_ / 8, oh_ / 8);
    eighth_b_ = make_target(ow_ / 8, oh_ / 8);
    blur_full_ = make_target(ow_, oh_);
    scratch_ = make_target(ow_, oh_);
    blur_ok_ = scene_ && half_ && quarter_ && eighth_a_ && eighth_b_ && blur_full_ && scratch_;
    if (!scene_) std::fprintf(stderr, "Aviso: sem render targets, blur desativado.\n");
}

void Renderer::shutdown() {
    SDL_DelEventWatch(&Renderer::on_window_event, this);
    clear_images();
    for (auto& [k, t] : slices_) {
        if (t) SDL_DestroyTexture(t);
    }
    slices_.clear();

    for (auto& [k, e] : text_cache_) {
        if (e.tex) SDL_DestroyTexture(e.tex);
    }
    text_cache_.clear();

    for (auto& [k, f] : fonts_) {
        if (f) TTF_CloseFont(f);
    }
    fonts_.clear();
    for (auto& [k, f] : mono_fonts_) {
        if (f) TTF_CloseFont(f);
    }
    mono_fonts_.clear();

    if (glow_tex_) SDL_DestroyTexture(glow_tex_);
    glow_tex_ = nullptr;

    if (ren_) {
        SDL_SetRenderTarget(ren_, nullptr);
        destroy_targets();
        SDL_DestroyRenderer(ren_);
        ren_ = nullptr;
    }

    if (window_) {
        SDL_DestroyWindow(window_);
        window_ = nullptr;
    }

    TTF_Quit();
    SDL_Quit();
}

int Renderer::on_window_event(void* self, SDL_Event* e) {
    if (e->type == SDL_WINDOWEVENT &&
        (e->window.event == SDL_WINDOWEVENT_SIZE_CHANGED || e->window.event == SDL_WINDOWEVENT_RESIZED ||
         e->window.event == SDL_WINDOWEVENT_EXPOSED))
        static_cast<Renderer*>(self)->resize_pending_ = true;
    return 0;
}

void Renderer::begin_frame() {
    if (resize_pending_.exchange(false)) {
        int w = 0, h = 0;
        SDL_GetRendererOutputSize(ren_, &w, &h);
        if (w != ow_ || h != oh_) recreate_targets();
    }
    if (scene_) {
        SDL_SetRenderTarget(ren_, scene_);
        SDL_SetRenderDrawColor(ren_, 0, 0, 0, 255);
        SDL_RenderClear(ren_);
    }
    blur_valid_ = false;
}

void Renderer::end_frame() {
    if (scene_) {
        SDL_SetRenderTarget(ren_, nullptr);
        SDL_SetTextureBlendMode(scene_, SDL_BLENDMODE_NONE);
        SDL_RenderCopy(ren_, scene_, nullptr, nullptr);
    }
    SDL_RenderPresent(ren_);
}

SDL_Rect Renderer::to_px(float x, float y, float w, float h) const {
    int x0 = static_cast<int>(std::lround(offset_x_ + x * s_));
    int y0 = static_cast<int>(std::lround(offset_y_ + y * s_));
    int x1 = static_cast<int>(std::lround(offset_x_ + (x + w) * s_));
    int y1 = static_cast<int>(std::lround(offset_y_ + (y + h) * s_));
    return {x0, y0, x1 - x0, y1 - y0};
}

void Renderer::clear(Color c) {
    SDL_SetRenderDrawColor(ren_, c.r, c.g, c.b, c.a);
    SDL_RenderClear(ren_);
}

void Renderer::rect(float x, float y, float w, float h, Color c) {
    if (c.a == 0) return;
    SDL_Rect d = to_px(x, y, w, h);
    SDL_SetRenderDrawBlendMode(ren_, SDL_BLENDMODE_BLEND);
    SDL_SetRenderDrawColor(ren_, c.r, c.g, c.b, c.a);
    SDL_RenderFillRect(ren_, &d);
}

SDL_Texture* Renderer::slice(int r, int thick) {
    int key = r * 256 + thick;
    auto it = slices_.find(key);
    if (it != slices_.end()) return it->second;

    const int T = 2 * r + 2;
    SDL_Surface* s = SDL_CreateRGBSurfaceWithFormat(0, T, T, 32, SDL_PIXELFORMAT_RGBA32);
    if (!s) return nullptr;

    const float half = T * 0.5f;
    const float b = half - r;
    for (int y = 0; y < T; ++y) {
        auto* row = static_cast<uint8_t*>(s->pixels) + y * s->pitch;
        for (int x = 0; x < T; ++x) {
            float px = std::fabs(x + 0.5f - half) - b;
            float py = std::fabs(y + 0.5f - half) - b;
            float d = std::sqrt(std::max(px, 0.f) * std::max(px, 0.f) +
                                std::max(py, 0.f) * std::max(py, 0.f)) +
                      std::min(std::max(px, py), 0.f) - r;
            float cov = std::clamp(0.5f - d, 0.f, 1.f);
            if (thick > 0) cov -= std::clamp(0.5f - (d + thick), 0.f, 1.f);
            row[x * 4 + 0] = row[x * 4 + 1] = row[x * 4 + 2] = 255;
            row[x * 4 + 3] = static_cast<uint8_t>(std::clamp(cov, 0.f, 1.f) * 255.f);
        }
    }

    SDL_Texture* t = SDL_CreateTextureFromSurface(ren_, s);
    SDL_FreeSurface(s);
    if (!t) return nullptr;
    SDL_SetTextureScaleMode(t, SDL_ScaleModeNearest);
    SDL_SetTextureBlendMode(t, SDL_BLENDMODE_BLEND);
    slices_[key] = t;
    return t;
}

void Renderer::draw_nine(SDL_Texture* t, int r, const SDL_Rect& d) {
    if (!t) return;
    const int mw = d.w - 2 * r;
    const int mh = d.h - 2 * r;
    auto cp = [&](int sx, int sy, int sw, int sh, int dx, int dy, int dw, int dh) {
        if (dw <= 0 || dh <= 0) return;
        SDL_Rect s{sx, sy, sw, sh};
        SDL_Rect dd{dx, dy, dw, dh};
        SDL_RenderCopy(ren_, t, &s, &dd);
    };
    cp(0, 0, r, r, d.x, d.y, r, r);
    cp(r + 2, 0, r, r, d.x + d.w - r, d.y, r, r);
    cp(0, r + 2, r, r, d.x, d.y + d.h - r, r, r);
    cp(r + 2, r + 2, r, r, d.x + d.w - r, d.y + d.h - r, r, r);
    cp(r, 0, 2, r, d.x + r, d.y, mw, r);
    cp(r, r + 2, 2, r, d.x + r, d.y + d.h - r, mw, r);
    cp(0, r, r, 2, d.x, d.y + r, r, mh);
    cp(r + 2, r, r, 2, d.x + d.w - r, d.y + r, r, mh);
    cp(r, r, 2, 2, d.x + r, d.y + r, mw, mh);
}

void Renderer::rrect(float x, float y, float w, float h, float radius, Color c) {
    if (c.a == 0) return;
    SDL_Rect d = to_px(x, y, w, h);
    if (d.w <= 0 || d.h <= 0) return;
    int rp = std::min(static_cast<int>(std::lround(radius * s_)), std::min(d.w, d.h) / 2);
    if (rp <= 0) {
        rect(x, y, w, h, c);
        return;
    }
    SDL_Texture* t = slice(rp, 0);
    if (!t) return;
    SDL_SetTextureBlendMode(t, SDL_BLENDMODE_BLEND);
    SDL_SetTextureColorMod(t, c.r, c.g, c.b);
    SDL_SetTextureAlphaMod(t, c.a);
    draw_nine(t, rp, d);
}

void Renderer::rrect_outline(float x, float y, float w, float h, float radius, float thickness, Color c) {
    if (c.a == 0) return;
    SDL_Rect d = to_px(x, y, w, h);
    if (d.w <= 0 || d.h <= 0) return;
    int tp = std::max(1, static_cast<int>(std::lround(thickness * s_)));
    int rp = std::min(std::max(static_cast<int>(std::lround(radius * s_)), tp + 1), std::min(d.w, d.h) / 2);
    if (rp <= tp) {
        rect(x, y, w, thickness, c);
        rect(x, y + h - thickness, w, thickness, c);
        rect(x, y, thickness, h, c);
        rect(x + w - thickness, y, thickness, h, c);
        return;
    }
    SDL_Texture* t = slice(rp, tp);
    if (!t) return;
    SDL_SetTextureBlendMode(t, SDL_BLENDMODE_BLEND);
    SDL_SetTextureColorMod(t, c.r, c.g, c.b);
    SDL_SetTextureAlphaMod(t, c.a);
    draw_nine(t, rp, d);
}

void Renderer::circle(float cx, float cy, float radius, Color c) {
    rrect(cx - radius, cy - radius, radius * 2, radius * 2, radius, c);
}

void Renderer::shadow(float x, float y, float w, float h, float radius, float spread, Color c, float offset_y) {
    const int N = 8;
    for (int i = N; i >= 1; --i) {
        float k = static_cast<float>(i) / N;
        float e = spread * k;
        float a = (1.f - k) * (1.f - k) * 0.9f + 0.04f;
        rrect(x - e, y - e + offset_y, w + 2 * e, h + 2 * e, radius + e, fade(c, a / N * 2.2f));
    }
}

void Renderer::gradient(float x, float y, float w, float h, Color top, Color bottom) {
#if SDL_VERSION_ATLEAST(2, 0, 18)
    float x0 = offset_x_ + x * s_;
    float y0 = offset_y_ + y * s_;
    float x1 = offset_x_ + (x + w) * s_;
    float y1 = offset_y_ + (y + h) * s_;
    SDL_Color ct{top.r, top.g, top.b, top.a};
    SDL_Color cb{bottom.r, bottom.g, bottom.b, bottom.a};
    SDL_Vertex v[4] = {
        {{x0, y0}, ct, {0, 0}},
        {{x1, y0}, ct, {0, 0}},
        {{x0, y1}, cb, {0, 0}},
        {{x1, y1}, cb, {0, 0}}
    };
    const int idx[6] = {0, 1, 2, 2, 1, 3};
    SDL_SetRenderDrawBlendMode(ren_, SDL_BLENDMODE_BLEND);
    SDL_RenderGeometry(ren_, nullptr, v, 4, idx, 6);
#else
    rect(x, y, w, h, mix(top, bottom, 0.5f));
#endif
}

void Renderer::glow(float cx, float cy, float radius, Color c) {
    if (c.a == 0 || !glow_tex_) return;
    SDL_Rect d = to_px(cx - radius, cy - radius, radius * 2, radius * 2);
    SDL_SetTextureBlendMode(glow_tex_, SDL_BLENDMODE_ADD);
    SDL_SetTextureColorMod(glow_tex_, c.r, c.g, c.b);
    SDL_SetTextureAlphaMod(glow_tex_, c.a);
    SDL_RenderCopy(ren_, glow_tex_, nullptr, &d);
}

void Renderer::ribbon(const std::vector<Vec2>& pts, float thickness, Color c) {
#if SDL_VERSION_ATLEAST(2, 0, 18)
    if (pts.size() < 2 || c.a == 0) return;
    std::vector<SDL_Vertex> v;
    std::vector<int> idx;
    v.reserve(pts.size() * 3);
    SDL_Color mid{c.r, c.g, c.b, c.a};
    SDL_Color edge{c.r, c.g, c.b, 0};
    for (const auto& p : pts) {
        float px = offset_x_ + p.x * s_;
        float py = offset_y_ + p.y * s_;
        float t = thickness * 0.5f * s_;
        v.push_back({{px, py - t}, edge, {0, 0}});
        v.push_back({{px, py}, mid, {0, 0}});
        v.push_back({{px, py + t}, edge, {0, 0}});
    }
    for (size_t i = 0; i + 1 < pts.size(); ++i) {
        int a = static_cast<int>(i * 3);
        int b = a + 3;
        idx.insert(idx.end(), {a, a + 1, b, a + 1, b + 1, b});
        idx.insert(idx.end(), {a + 1, a + 2, b + 1, a + 2, b + 2, b + 1});
    }
    SDL_SetRenderDrawBlendMode(ren_, SDL_BLENDMODE_ADD);
    SDL_RenderGeometry(ren_, nullptr, v.data(), static_cast<int>(v.size()), idx.data(), static_cast<int>(idx.size()));
    SDL_SetRenderDrawBlendMode(ren_, SDL_BLENDMODE_BLEND);
#else
    (void)pts;
    (void)thickness;
    (void)c;
#endif
}

void Renderer::clip(float x, float y, float w, float h) {
    SDL_Rect d = to_px(x, y, w, h);
    SDL_RenderSetClipRect(ren_, &d);
}

void Renderer::unclip() {
    SDL_RenderSetClipRect(ren_, nullptr);
}

TTF_Font* Renderer::font(int px, bool bold) {
    int key = px * 2 + (bold ? 1 : 0);
    auto it = fonts_.find(key);
    if (it != fonts_.end()) return it->second;
    const std::string& path = (bold && !font_bold_.empty()) ? font_bold_ : font_regular_;
    TTF_Font* f = TTF_OpenFont(path.c_str(), px);
    if (f) {
        if (bold && font_bold_.empty()) TTF_SetFontStyle(f, TTF_STYLE_BOLD);
        TTF_SetFontHinting(f, TTF_HINTING_LIGHT);
    }
    fonts_[key] = f;
    return f;
}

void Renderer::text(const std::string& s, float size, Color c, float x, float y, Anchor a, bool bold, float scale) {
    if (s.empty() || c.a == 0) return;
    int px = std::max(8, static_cast<int>(std::lround(size * s_)));
    std::string key = std::string(bold ? "B" : "R") + std::to_string(px) + "|" + s;
    auto it = text_cache_.find(key);
    if (it == text_cache_.end()) {
        if (text_cache_.size() > 3000) {
            for (auto& [k, e] : text_cache_) {
                if (e.tex) SDL_DestroyTexture(e.tex);
            }
            text_cache_.clear();
        }
        TTF_Font* f = font(px, bold);
        if (!f) return;
        SDL_Surface* surf = TTF_RenderUTF8_Blended(f, s.c_str(), SDL_Color{255, 255, 255, 255});
        if (!surf) return;
        TexEntry e;
        e.tex = SDL_CreateTextureFromSurface(ren_, surf);
        e.w = surf->w;
        e.h = surf->h;
        SDL_FreeSurface(surf);
        if (!e.tex) return;
        SDL_SetTextureBlendMode(e.tex, SDL_BLENDMODE_BLEND);
        it = text_cache_.emplace(key, e).first;
    }

    const TexEntry& e = it->second;
    float w = e.w * scale;
    float h = e.h * scale;
    float ax = offset_x_ + x * s_;
    float ay = offset_y_ + y * s_;
    switch (a) {
        case Anchor::TL: break;
        case Anchor::TC: ax -= w / 2; break;
        case Anchor::TR: ax -= w; break;
        case Anchor::ML: ay -= h / 2; break;
        case Anchor::MC: ax -= w / 2; ay -= h / 2; break;
        case Anchor::MR: ax -= w; ay -= h / 2; break;
    }
    SDL_Rect d{
        static_cast<int>(std::lround(ax)),
        static_cast<int>(std::lround(ay)),
        static_cast<int>(std::lround(w)),
        static_cast<int>(std::lround(h))
    };
    SDL_SetTextureColorMod(e.tex, c.r, c.g, c.b);
    SDL_SetTextureAlphaMod(e.tex, c.a);
    SDL_RenderCopy(ren_, e.tex, nullptr, &d);
}

void Renderer::screen_to_virtual(int wx, int wy, float& vx, float& vy) const {
    int ww = 0, wh = 0;
    SDL_GetWindowSize(window_, &ww, &wh);
    const float kx = ww > 0 ? static_cast<float>(ow_) / static_cast<float>(ww) : 1.f;
    const float ky = wh > 0 ? static_cast<float>(oh_) / static_cast<float>(wh) : 1.f;
    vx = (static_cast<float>(wx) * kx - offset_x_) / s_;
    vy = (static_cast<float>(wy) * ky - offset_y_) / s_;
}

void Renderer::set_cursor_visible(bool on) { SDL_ShowCursor(on ? SDL_ENABLE : SDL_DISABLE); }

TTF_Font* Renderer::font_mono(int px) {
    auto it = mono_fonts_.find(px);
    if (it != mono_fonts_.end()) return it->second;
    TTF_Font* f = TTF_OpenFont(font_mono_path_.c_str(), px);
    if (f) TTF_SetFontHinting(f, TTF_HINTING_LIGHT);
    mono_fonts_[px] = f;
    return f;
}

float Renderer::mono_advance(float size) {
    const int px = std::max(8, static_cast<int>(std::lround(size * s_)));
    TTF_Font* f = font_mono(px);
    if (!f) return size * 0.6f;
    int adv = 0;
    if (TTF_GlyphMetrics(f, 'M', nullptr, nullptr, nullptr, nullptr, &adv) != 0 || adv <= 0) return size * 0.6f;
    return static_cast<float>(adv) / s_;
}

void Renderer::text_mono(const std::string& s, float size, Color c, float x, float y, Anchor a) {
    if (s.empty() || c.a == 0) return;
    const int px = std::max(8, static_cast<int>(std::lround(size * s_)));
    const std::string key = "M" + std::to_string(px) + "|" + s;
    auto it = text_cache_.find(key);
    if (it == text_cache_.end()) {
        if (text_cache_.size() > 3000) {
            for (auto& [k, e] : text_cache_) {
                if (e.tex) SDL_DestroyTexture(e.tex);
            }
            text_cache_.clear();
        }
        TTF_Font* f = font_mono(px);
        if (!f) return;
        SDL_Surface* surf = TTF_RenderUTF8_Blended(f, s.c_str(), SDL_Color{255, 255, 255, 255});
        if (!surf) return;
        TexEntry e;
        e.tex = SDL_CreateTextureFromSurface(ren_, surf);
        e.w = surf->w;
        e.h = surf->h;
        SDL_FreeSurface(surf);
        if (!e.tex) return;
        SDL_SetTextureBlendMode(e.tex, SDL_BLENDMODE_BLEND);
        it = text_cache_.emplace(key, e).first;
    }
    const TexEntry& e = it->second;
    float ax = offset_x_ + x * s_, ay = offset_y_ + y * s_;
    const float w = static_cast<float>(e.w), h = static_cast<float>(e.h);
    switch (a) {
        case Anchor::TL: break;
        case Anchor::TC: ax -= w / 2; break;
        case Anchor::TR: ax -= w; break;
        case Anchor::ML: ay -= h / 2; break;
        case Anchor::MC: ax -= w / 2; ay -= h / 2; break;
        case Anchor::MR: ax -= w; ay -= h / 2; break;
    }
    SDL_Rect d{static_cast<int>(std::lround(ax)), static_cast<int>(std::lround(ay)), e.w, e.h};
    SDL_SetTextureColorMod(e.tex, c.r, c.g, c.b);
    SDL_SetTextureAlphaMod(e.tex, c.a);
    SDL_RenderCopy(ren_, e.tex, nullptr, &d);
}

float Renderer::text_width(const std::string& s, float size, bool bold) {
    if (s.empty()) return 0.f;
    int px = std::max(8, static_cast<int>(std::lround(size * s_)));
    TTF_Font* f = font(px, bold);
    if (!f) return 0.f;
    int w = 0;
    int h = 0;
    TTF_SizeUTF8(f, s.c_str(), &w, &h);
    return w / s_;
}

void Renderer::box_pass(SDL_Texture* src, SDL_Texture* dst, int dx, int dy, int w, int h) {
    SDL_SetRenderTarget(ren_, dst);
    SDL_SetTextureBlendMode(src, SDL_BLENDMODE_NONE);
    SDL_SetTextureAlphaMod(src, 255);
    SDL_RenderCopy(ren_, src, nullptr, nullptr);
    SDL_SetTextureBlendMode(src, SDL_BLENDMODE_BLEND);
    SDL_Rect a{-dx, -dy, w, h};
    SDL_Rect b{dx, dy, w, h};
    SDL_SetTextureAlphaMod(src, 128);
    SDL_RenderCopy(ren_, src, nullptr, &a);
    SDL_SetTextureAlphaMod(src, 85);
    SDL_RenderCopy(ren_, src, nullptr, &b);
    SDL_SetTextureAlphaMod(src, 255);
    SDL_SetTextureBlendMode(src, SDL_BLENDMODE_NONE);
}

void Renderer::capture_blur() {
    if (!blur_ok_ || !blur_enabled_) {
        blur_valid_ = false;
        return;
    }
    auto copy = [&](SDL_Texture* src, SDL_Texture* dst) {
        SDL_SetRenderTarget(ren_, dst);
        SDL_SetTextureBlendMode(src, SDL_BLENDMODE_NONE);
        SDL_SetTextureAlphaMod(src, 255);
        SDL_RenderCopy(ren_, src, nullptr, nullptr);
    };
    copy(scene_, half_);
    copy(half_, quarter_);
    copy(quarter_, eighth_a_);
    const int ew = std::max(1, ow_ / 8);
    const int eh = std::max(1, oh_ / 8);
    for (int i = 0; i < 3; ++i) {
        box_pass(eighth_a_, eighth_b_, 1, 0, ew, eh);
        box_pass(eighth_b_, eighth_a_, 0, 1, ew, eh);
    }
    copy(eighth_a_, blur_full_);
    SDL_SetRenderTarget(ren_, scene_);
    blur_valid_ = true;
}

void Renderer::blur_full(float alpha) {
    if (!blur_valid_ || alpha <= 0.002f) return;
    SDL_SetTextureBlendMode(blur_full_, alpha >= 0.998f ? SDL_BLENDMODE_NONE : SDL_BLENDMODE_BLEND);
    SDL_SetTextureAlphaMod(blur_full_, static_cast<Uint8>(std::clamp(alpha, 0.f, 1.f) * 255.f));
    SDL_RenderCopy(ren_, blur_full_, nullptr, nullptr);
}

void Renderer::glass(float x, float y, float w, float h, float radius, Color tint, float alpha, bool outline) {
    if (alpha <= 0.002f) return;
    SDL_Rect P = to_px(x, y, w, h);
    int rp = std::min(static_cast<int>(std::lround(radius * s_)), std::min(P.w, P.h) / 2);
    bool inside = P.x >= 0 && P.y >= 0 && P.x + P.w <= ow_ && P.y + P.h <= oh_ && P.w > 1 && P.h > 1;

    if (blur_valid_ && custom_blend_ok_ && inside && rp > 0) {
        SDL_Rect dst{0, 0, P.w, P.h};
        SDL_SetRenderTarget(ren_, scratch_);
        SDL_SetTextureBlendMode(blur_full_, SDL_BLENDMODE_NONE);
        SDL_SetTextureAlphaMod(blur_full_, 255);
        SDL_RenderCopy(ren_, blur_full_, &P, &dst);
        SDL_Texture* m = slice(rp, 0);
        if (m) {
            SDL_SetTextureBlendMode(m, mask_mode_);
            SDL_SetTextureColorMod(m, 255, 255, 255);
            SDL_SetTextureAlphaMod(m, 255);
            draw_nine(m, rp, dst);
            SDL_SetTextureBlendMode(m, SDL_BLENDMODE_BLEND);
            SDL_SetRenderTarget(ren_, scene_);
            SDL_SetTextureBlendMode(scratch_, SDL_BLENDMODE_BLEND);
            SDL_SetTextureAlphaMod(scratch_, static_cast<Uint8>(std::clamp(alpha, 0.f, 1.f) * 255.f));
            SDL_RenderCopy(ren_, scratch_, &dst, &P);
        } else {
            SDL_SetRenderTarget(ren_, scene_);
        }
    } else {
        rrect(x, y, w, h, radius, fade(theme::glass_dark, alpha));
    }
    rrect(x, y, w, h, radius, fade(tint, alpha));
    if (outline) rrect_outline(x, y, w, h, radius, 1.5f, fade(Color{255, 255, 255, 64}, alpha));
}
