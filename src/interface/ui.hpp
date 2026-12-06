#pragma once
// ui.hpp - tipos basicos de UI do BurpOS: cores, tema, easing, animacao e
// entrada no estilo console (D-pad + botoes de face), nunca "tecla de PC".

#include <SDL2/SDL.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

namespace ui {

// ---------------------------------------------------------------- cores ----
struct Color {
    uint8_t r = 255, g = 255, b = 255, a = 255;
};

struct Vec2 {
    float x = 0.f, y = 0.f;
};

inline Color with_alpha(Color c, float a01) {
    c.a = static_cast<uint8_t>(std::clamp(a01 * 255.f, 0.f, 255.f));
    return c;
}

// Multiplica o alpha atual (usado para fade de elementos inteiros)
inline Color fade(Color c, float k) {
    c.a = static_cast<uint8_t>(std::clamp(c.a * k, 0.f, 255.f));
    return c;
}

inline Color mix(Color a, Color b, float t) {
    auto l = [t](uint8_t x, uint8_t y) {
        return static_cast<uint8_t>(x + (y - x) * std::clamp(t, 0.f, 1.f));
    };
    return {l(a.r, b.r), l(a.g, b.g), l(a.b, b.b), l(a.a, b.a)};
}

namespace theme {
constexpr Color black{0, 0, 0, 255};
constexpr Color white{255, 255, 255, 255};
constexpr Color bg_top{12, 30, 86, 255};
constexpr Color bg_bottom{3, 7, 22, 255};
constexpr Color accent{64, 156, 255, 255};
constexpr Color accent2{120, 90, 255, 255};
constexpr Color text{240, 244, 255, 255};
constexpr Color text_dim{165, 180, 212, 255};
constexpr Color glass_tint{255, 255, 255, 26};
constexpr Color glass_dark{8, 14, 38, 120};
constexpr Color ok{90, 220, 140, 255};
constexpr Color warn{255, 190, 80, 255};
constexpr Color danger{255, 96, 110, 255};

// Cores de perfil / tiles
constexpr Color palette[] = {
    {64, 156, 255, 255}, {255, 120, 90, 255}, {120, 210, 140, 255},
    {190, 120, 255, 255}, {255, 200, 80, 255}, {80, 210, 220, 255},
};
constexpr int palette_size = 6;
}  // namespace theme

// --------------------------------------------------------------- easing ----
inline float clamp01(float v) { return std::clamp(v, 0.f, 1.f); }
inline float lerpf(float a, float b, float t) { return a + (b - a) * t; }
// Rampa linear 0..1 entre dois instantes
inline float ramp(float t, float a, float b) { return clamp01((t - a) / (b - a)); }

inline float ease_out_cubic(float t) {
    t = clamp01(t);
    float u = 1.f - t;
    return 1.f - u * u * u;
}
inline float ease_in_out_cubic(float t) {
    t = clamp01(t);
    return t < 0.5f ? 4.f * t * t * t : 1.f - std::pow(-2.f * t + 2.f, 3.f) / 2.f;
}
inline float ease_out_back(float t) {
    t = clamp01(t);
    const float c1 = 1.70158f, c3 = c1 + 1.f;
    return 1.f + c3 * std::pow(t - 1.f, 3.f) + c1 * std::pow(t - 1.f, 2.f);
}

// Valor que persegue um alvo de forma suave, independente de FPS
struct Smooth {
    float value = 0.f, target = 0.f;
    void snap(float v) { value = target = v; }
    void to(float v) { target = v; }
    void update(float dt, float speed = 14.f) {
        value += (target - value) * (1.f - std::exp(-speed * dt));
        if (std::fabs(target - value) < 0.0005f) value = target;
    }
};

// ------------------------------------------------------- entrada console ----
// Nomes baseados no controle. Teclado: Enter=Confirm, Esc/Backspace=Back,
// Z=Square, X=Triangle, Tab/F1=Options, Q/E=L1/R1, WASD/setas = D-pad.
enum class Action {
    None,
    Up, Down, Left, Right,
    Confirm,   // Cross / A
    Back,      // Circle / B
    Square,    // Square / X
    Triangle,  // Triangle / Y
    Options,   // Start / Options
    L1, R1,
};

enum class Anchor { TL, TC, TR, ML, MC, MR };
enum class Btn { Cross, Circle, Square, Triangle, Options, L1, R1 };

class InputMapper {
public:
    ~InputMapper() { close_pad(); }

    void init() {
        for (int i = 0; i < SDL_NumJoysticks(); ++i)
            if (SDL_IsGameController(i)) { open_pad(i); break; }
    }

    void handle_event(const SDL_Event& e, std::vector<Action>& out) {
        switch (e.type) {
            case SDL_KEYDOWN: {
                SDL_Keycode k = e.key.keysym.sym;
                Action a = map_key(k);
                bool dir = a == Action::Up || a == Action::Down || a == Action::Left || a == Action::Right;
                if (e.key.repeat && !dir) break;  // so direcoes repetem
                if (a != Action::None) out.push_back(a);
            } break;
            case SDL_CONTROLLERBUTTONDOWN:
                switch (e.cbutton.button) {
                    case SDL_CONTROLLER_BUTTON_A: out.push_back(Action::Confirm); break;
                    case SDL_CONTROLLER_BUTTON_B: out.push_back(Action::Back); break;
                    case SDL_CONTROLLER_BUTTON_X: out.push_back(Action::Square); break;
                    case SDL_CONTROLLER_BUTTON_Y: out.push_back(Action::Triangle); break;
                    case SDL_CONTROLLER_BUTTON_START: out.push_back(Action::Options); break;
                    case SDL_CONTROLLER_BUTTON_LEFTSHOULDER: out.push_back(Action::L1); break;
                    case SDL_CONTROLLER_BUTTON_RIGHTSHOULDER: out.push_back(Action::R1); break;
                    default: break;
                }
                break;
            case SDL_CONTROLLERDEVICEADDED:
                if (!pad_) open_pad(e.cdevice.which);
                break;
            case SDL_CONTROLLERDEVICEREMOVED:
                if (pad_ && e.cdevice.which == SDL_JoystickInstanceID(SDL_GameControllerGetJoystick(pad_)))
                    close_pad();
                break;
            default: break;
        }
    }

    // D-pad e analogico esquerdo com auto-repeat (atraso + taxa)
    void update(float dt, std::vector<Action>& out) {
        Action d = Action::None;
        if (pad_) {
            auto btn = [&](SDL_GameControllerButton b) { return SDL_GameControllerGetButton(pad_, b) != 0; };
            float ax = SDL_GameControllerGetAxis(pad_, SDL_CONTROLLER_AXIS_LEFTX) / 32767.f;
            float ay = SDL_GameControllerGetAxis(pad_, SDL_CONTROLLER_AXIS_LEFTY) / 32767.f;
            if (btn(SDL_CONTROLLER_BUTTON_DPAD_UP)) d = Action::Up;
            else if (btn(SDL_CONTROLLER_BUTTON_DPAD_DOWN)) d = Action::Down;
            else if (btn(SDL_CONTROLLER_BUTTON_DPAD_LEFT)) d = Action::Left;
            else if (btn(SDL_CONTROLLER_BUTTON_DPAD_RIGHT)) d = Action::Right;
            else if (std::fabs(ax) > 0.55f || std::fabs(ay) > 0.55f) {
                if (std::fabs(ax) > std::fabs(ay)) d = ax > 0 ? Action::Right : Action::Left;
                else d = ay > 0 ? Action::Down : Action::Up;
            }
        }
        if (d != held_) {
            held_ = d;
            timer_ = 0.38f;
            if (d != Action::None) out.push_back(d);
        } else if (d != Action::None) {
            timer_ -= dt;
            if (timer_ <= 0.f) { timer_ = 0.09f; out.push_back(d); }
        }
    }

private:
    static Action map_key(SDL_Keycode k) {
        switch (k) {
            case SDLK_UP: case SDLK_w: return Action::Up;
            case SDLK_DOWN: case SDLK_s: return Action::Down;
            case SDLK_LEFT: case SDLK_a: return Action::Left;
            case SDLK_RIGHT: case SDLK_d: return Action::Right;
            case SDLK_RETURN: case SDLK_KP_ENTER: return Action::Confirm;
            case SDLK_BACKSPACE: case SDLK_ESCAPE: return Action::Back;
            case SDLK_z: return Action::Square;
            case SDLK_x: return Action::Triangle;
            case SDLK_TAB: case SDLK_F1: return Action::Options;
            case SDLK_q: return Action::L1;
            case SDLK_e: return Action::R1;
            default: return Action::None;
        }
    }
    void open_pad(int idx) { pad_ = SDL_GameControllerOpen(idx); }
    void close_pad() {
        if (pad_) SDL_GameControllerClose(pad_);
        pad_ = nullptr;
    }

    SDL_GameController* pad_ = nullptr;
    Action held_ = Action::None;
    float timer_ = 0.f;
};

}  // namespace ui