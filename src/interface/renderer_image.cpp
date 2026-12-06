// renderer_image.cpp - carregamento e desenho de imagens (cover/art dos apps).
// Usa SDL2_image se disponivel (PNG/JPG/WEBP); senao so BMP.

#include "renderer.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>

#if defined(__has_include)
#if __has_include(<SDL2/SDL_image.h>)
#include <SDL2/SDL_image.h>
#define BURPOS_HAS_IMG 1
#endif
#endif

const Image* Renderer::load_image(const std::string& path) {
    if (path.empty() || !ren_) return nullptr;
    auto it = images_.find(path);
    if (it != images_.end()) return it->second.tex ? &it->second : nullptr;

    Image img;
    SDL_Surface* s = nullptr;
#ifdef BURPOS_HAS_IMG
    static bool inited = false;
    if (!inited) {
        IMG_Init(IMG_INIT_PNG | IMG_INIT_JPG | IMG_INIT_WEBP);
        inited = true;
    }
    s = IMG_Load(path.c_str());
#else
    s = SDL_LoadBMP(path.c_str());
#endif
    if (s) {
        img.w = s->w;
        img.h = s->h;
        img.tex = SDL_CreateTextureFromSurface(ren_, s);
        SDL_FreeSurface(s);
        if (img.tex) {
            SDL_SetTextureScaleMode(img.tex, SDL_ScaleModeLinear);
            SDL_SetTextureBlendMode(img.tex, SDL_BLENDMODE_BLEND);
        }
    } else {
        std::fprintf(stderr, "Imagem nao carregada: %s\n", path.c_str());
    }
    auto res = images_.emplace(path, img).first;  // guarda ate falhas (nao tenta de novo)
    return res->second.tex ? &res->second : nullptr;
}

void Renderer::clear_images() {
    for (auto& [k, im] : images_) {
        if (im.tex) SDL_DestroyTexture(im.tex);
    }
    images_.clear();
}

void Renderer::image(const Image* img, float x, float y, float w, float h, float radius,
                     float alpha, float dim, bool cover) {
    if (!img || !img->tex || alpha <= 0.002f) return;
    SDL_Rect P = to_px(x, y, w, h);
    if (P.w <= 0 || P.h <= 0) return;

    SDL_Rect src{0, 0, img->w, img->h};
    if (cover && img->w > 0 && img->h > 0) {
        const float ta = static_cast<float>(P.w) / P.h;
        const float ia = static_cast<float>(img->w) / img->h;
        if (ia > ta) {
            src.w = static_cast<int>(std::lround(img->h * ta));
            src.x = (img->w - src.w) / 2;
        } else {
            src.h = static_cast<int>(std::lround(img->w / ta));
            src.y = (img->h - src.h) / 2;
        }
    }

    const Uint8 cm = static_cast<Uint8>(255.f * (1.f - std::clamp(dim, 0.f, 1.f)));
    const Uint8 am = static_cast<Uint8>(std::clamp(alpha, 0.f, 1.f) * 255.f);
    SDL_SetTextureColorMod(img->tex, cm, cm, cm);

    const int rp = std::min(static_cast<int>(std::lround(radius * s_)), std::min(P.w, P.h) / 2);
    if (rp > 0 && custom_blend_ok_ && scene_ && scratch_ && P.w <= ow_ && P.h <= oh_) {
        // desenha no scratch, aplica mascara de cantos arredondados e copia para a cena
        const SDL_Rect dst{0, 0, P.w, P.h};
        SDL_SetRenderTarget(ren_, scratch_);
        SDL_SetTextureBlendMode(img->tex, SDL_BLENDMODE_NONE);
        SDL_SetTextureAlphaMod(img->tex, 255);
        SDL_RenderCopy(ren_, img->tex, &src, &dst);
        if (SDL_Texture* m = slice(rp, 0)) {
            SDL_SetTextureBlendMode(m, mask_mode_);
            SDL_SetTextureColorMod(m, 255, 255, 255);
            SDL_SetTextureAlphaMod(m, 255);
            draw_nine(m, rp, dst);
            SDL_SetTextureBlendMode(m, SDL_BLENDMODE_BLEND);
        }
        SDL_SetRenderTarget(ren_, scene_);
        SDL_SetTextureBlendMode(scratch_, SDL_BLENDMODE_BLEND);
        SDL_SetTextureAlphaMod(scratch_, am);
        SDL_RenderCopy(ren_, scratch_, &dst, &P);
        SDL_SetTextureBlendMode(img->tex, SDL_BLENDMODE_BLEND);
        return;
    }

    SDL_SetTextureBlendMode(img->tex, SDL_BLENDMODE_BLEND);
    SDL_SetTextureAlphaMod(img->tex, am);
    SDL_RenderCopy(ren_, img->tex, &src, &P);
    SDL_SetTextureAlphaMod(img->tex, 255);
}