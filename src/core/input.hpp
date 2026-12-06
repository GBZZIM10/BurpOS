#pragma once

#include "state.hpp"

#include <SDL2/SDL.h>

#include <chrono>
#include <deque>
#include <functional>
#include <string>
#include <unordered_map>

// Teclado/controle -> InputAction. Mapeamentos configuraveis em
// <BURPOS_DATA>/input.cfg (linhas "ACAO=tecla1,tecla2", ex.: CONFIRM=Return,Space).
class InputManager {
public:
    InputManager();
    ~InputManager();

    InputManager(const InputManager&) = delete;
    InputManager& operator=(const InputManager&) = delete;

    InputAction ler_acao();

    // Gancho opcional de eventos SDL (ex.: editor de desenvolvedor). Se devolver true,
    // o evento foi consumido e NAO vira acao do shell. SDL_QUIT nunca e interceptado.
    using EventTap = std::function<bool(const SDL_Event&)>;
    void set_event_tap(EventTap tap) { tap_ = std::move(tap); }

    bool has_controller() const { return controller_ != nullptr; }
    std::string controller_name() const;
    // Guide, ou Select+Start juntos: saida de apps externos (ex.: navegador).
    bool exit_combo() const;
    float deadzone() const { return deadzone_; }
    void set_deadzone(float v) { deadzone_ = v < 0.2f ? 0.2f : (v > 0.9f ? 0.9f : v); }

private:
    SDL_GameController* controller_ = nullptr;
    SDL_JoystickID controller_id_ = -1;

    std::deque<InputAction> queue_;
    std::unordered_map<int, InputAction> key_map_;
    EventTap tap_;
    InputAction held_ = InputAction::NONE;
    std::chrono::steady_clock::time_point next_repeat_{};
    float deadzone_ = 0.55f;

    void abrir_controle();
    void fechar_controle();
    void carregar_mapa();
    void poll_held();
    InputAction converter_tecla(SDL_Keycode key) const;
    InputAction converter_botao(SDL_GameControllerButton button) const;
};
