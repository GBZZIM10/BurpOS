#pragma once

#include <SDL2/SDL.h>
#include <SDL2/SDL_ttf.h>

#include <atomic>
#include <string>
#include <unordered_map>
#include <vector>

#include "ui.hpp"

struct Image {
    SDL_Texture* tex = nullptr;
    int w = 0;
    int h = 0;
};

class Renderer {
public:
    Renderer() = default;
    ~Renderer() { shutdown(); }
    Renderer(const Renderer&) = delete;
    Renderer& operator=(const Renderer&) = delete;

    bool init();
    void shutdown();

    const Image* load_image(const std::string& path);
    void clear_images();
    void image(const Image* img, float x, float y, float w, float h, float radius = 0.f,
               float alpha = 1.f, float dim = 0.f, bool cover = true);

    void begin_frame();
    void end_frame();

    float width() const { return 1440.f; }
    float height() const { return 900.f; }
    float scale() const { return s_; }

    // Mouse/janela -> coordenadas virtuais 1440x900 (usado pelo editor de desenvolvedor).
    void screen_to_virtual(int wx, int wy, float& vx, float& vy) const;
    void set_cursor_visible(bool on);

    // Texto monoespacado (editor de codigo). Avanco fixo por caractere.
    void text_mono(const std::string& s, float size, ui::Color c, float x, float y,
                   ui::Anchor a = ui::Anchor::TL);
    float mono_advance(float size);

    void clear(ui::Color c);
    void rect(float x, float y, float w, float h, ui::Color c);
    void rrect(float x, float y, float w, float h, float radius, ui::Color c);
    void rrect_outline(float x, float y, float w, float h, float radius, float thickness, ui::Color c);
    void circle(float cx, float cy, float radius, ui::Color c);
    void shadow(float x, float y, float w, float h, float radius, float spread, ui::Color c, float offset_y = 0.f);
    void gradient(float x, float y, float w, float h, ui::Color top, ui::Color bottom);
    void glow(float cx, float cy, float radius, ui::Color c);
    void ribbon(const std::vector<ui::Vec2>& pts, float thickness, ui::Color c);
    void clip(float x, float y, float w, float h);
    void unclip();

    void text(const std::string& s, float size, ui::Color c, float x, float y,
              ui::Anchor a = ui::Anchor::TL, bool bold = false, float scale = 1.f);
    float text_width(const std::string& s, float size, bool bold = false);

    void capture_blur();
    void blur_full(float alpha);
    void glass(float x, float y, float w, float h, float radius, ui::Color tint,
               float alpha = 1.f, bool outline = true);
    void set_blur_enabled(bool on) { blur_enabled_ = on; }
    bool blur_enabled() const { return blur_enabled_; }

private:
    SDL_Rect to_px(float x, float y, float w, float h) const;
    SDL_Texture* make_target(int w, int h);
    void destroy_targets();
    void recreate_targets();
    SDL_Texture* slice(int radius, int thick);
    void draw_nine(SDL_Texture* t, int r, const SDL_Rect& d);
    TTF_Font* font(int px, bool bold);
    TTF_Font* font_mono(int px);
    void box_pass(SDL_Texture* src, SDL_Texture* dst, int dx, int dy, int w, int h);

    static int on_window_event(void* self, SDL_Event* e);
    std::atomic<bool> resize_pending_{false};

    SDL_Window* window_ = nullptr;
    SDL_Renderer* ren_ = nullptr;

    int ow_ = 1280, oh_ = 720;
    float s_ = 1.f;
    float offset_x_ = 0.f;
    float offset_y_ = 0.f;

    SDL_Texture* scene_ = nullptr;
    SDL_Texture* half_ = nullptr;
    SDL_Texture* quarter_ = nullptr;
    SDL_Texture* eighth_a_ = nullptr;
    SDL_Texture* eighth_b_ = nullptr;
    SDL_Texture* blur_full_ = nullptr;
    SDL_Texture* scratch_ = nullptr;
    SDL_Texture* glow_tex_ = nullptr;

    bool blur_ok_ = false;
    bool blur_enabled_ = true;
    bool blur_valid_ = false;
    bool custom_blend_ok_ = false;
    SDL_BlendMode mask_mode_ = SDL_BLENDMODE_NONE;

    std::unordered_map<int, SDL_Texture*> slices_;
    std::unordered_map<std::string, Image> images_;

    struct TexEntry {
        SDL_Texture* tex = nullptr;
        int w = 0, h = 0;
    };
    std::unordered_map<std::string, TexEntry> text_cache_;
    std::unordered_map<int, TTF_Font*> fonts_;
    std::string font_regular_, font_bold_, font_mono_path_;
    std::unordered_map<int, TTF_Font*> mono_fonts_;
};
