#include "input.hpp"

#include <algorithm>
#include <cmath>
#include <fstream>
#include <sstream>

#include "core/paths.hpp"

namespace {

using Clock = std::chrono::steady_clock;

bool is_direction(InputAction a) {
    return a == InputAction::UP || a == InputAction::DOWN ||
           a == InputAction::LEFT || a == InputAction::RIGHT;
}

InputAction action_from_name(std::string n) {
    std::transform(n.begin(), n.end(), n.begin(),
                   [](unsigned char c) { return static_cast<char>(std::toupper(c)); });
    static const std::unordered_map<std::string, InputAction> names = {
        {"UP", InputAction::UP},         {"DOWN", InputAction::DOWN},
        {"LEFT", InputAction::LEFT},     {"RIGHT", InputAction::RIGHT},
        {"CONFIRM", InputAction::CONFIRM}, {"BACK", InputAction::BACK},
        {"OVERLAY", InputAction::TOGGLE_OVERLAY}, {"QUIT", InputAction::QUIT},
        {"OPTIONS", InputAction::OPTIONS}, {"SQUARE", InputAction::SQUARE},
        {"TRIANGLE", InputAction::TRIANGLE}, {"L1", InputAction::L1},
        {"R1", InputAction::R1}, {"GUIDE", InputAction::GUIDE}};
    auto it = names.find(n);
    return it == names.end() ? InputAction::NONE : it->second;
}

}  // namespace

InputManager::InputManager() {
    SDL_GameControllerEventState(SDL_ENABLE);
    carregar_mapa();
    abrir_controle();
}

InputManager::~InputManager() { fechar_controle(); }

std::string InputManager::controller_name() const {
    if (!controller_) return {};
    const char* n = SDL_GameControllerName(controller_);
    return n ? n : "Controller";
}

void InputManager::abrir_controle() {
    if (controller_) return;
    for (int i = 0; i < SDL_NumJoysticks(); ++i) {
        if (!SDL_IsGameController(i)) continue;
        controller_ = SDL_GameControllerOpen(i);
        if (controller_) {
            controller_id_ = SDL_JoystickInstanceID(SDL_GameControllerGetJoystick(controller_));
            break;
        }
    }
}

void InputManager::fechar_controle() {
    if (controller_) {
        SDL_GameControllerClose(controller_);
        controller_ = nullptr;
        controller_id_ = -1;
    }
    held_ = InputAction::NONE;
}

// Mapa padrao + sobrescritas do usuario (input.cfg).
void InputManager::carregar_mapa() {
    const std::pair<SDL_Keycode, InputAction> defaults[] = {
        {SDLK_UP, InputAction::UP},          {SDLK_w, InputAction::UP},
        {SDLK_DOWN, InputAction::DOWN},      {SDLK_s, InputAction::DOWN},
        {SDLK_LEFT, InputAction::LEFT},      {SDLK_a, InputAction::LEFT},
        {SDLK_RIGHT, InputAction::RIGHT},    {SDLK_d, InputAction::RIGHT},
        {SDLK_RETURN, InputAction::CONFIRM}, {SDLK_KP_ENTER, InputAction::CONFIRM},
        {SDLK_SPACE, InputAction::CONFIRM},  {SDLK_ESCAPE, InputAction::BACK},
        {SDLK_BACKSPACE, InputAction::BACK}, {SDLK_F1, InputAction::TOGGLE_OVERLAY},
        {SDLK_TAB, InputAction::OPTIONS},    {SDLK_o, InputAction::OPTIONS},
        {SDLK_z, InputAction::SQUARE},       {SDLK_x, InputAction::TRIANGLE},
        {SDLK_PAGEUP, InputAction::L1},      {SDLK_PAGEDOWN, InputAction::R1},
        {SDLK_q, InputAction::L1},           {SDLK_e, InputAction::R1},
        {SDLK_F10, InputAction::QUIT},       {SDLK_F2, InputAction::GUIDE},
        {SDLK_HOME, InputAction::GUIDE}};
    for (const auto& [k, a] : defaults) key_map_[k] = a;

    std::ifstream in(burpos::data_dir() + "/input.cfg");
    std::string line;
    while (in && std::getline(in, line)) {
        const auto eq = line.find('=');
        if (line.empty() || line[0] == '#' || eq == std::string::npos) continue;
        const InputAction action = action_from_name(line.substr(0, eq));
        if (action == InputAction::NONE) continue;
        // Tecla listada no arquivo passa a valer para a acao informada.
        std::stringstream keys(line.substr(eq + 1));
        std::string name;
        while (std::getline(keys, name, ',')) {
            const auto b = name.find_first_not_of(" \t\r");
            const auto e = name.find_last_not_of(" \t\r");
            if (b == std::string::npos) continue;
            const SDL_Keycode code = SDL_GetKeyFromName(name.substr(b, e - b + 1).c_str());
            if (code != SDLK_UNKNOWN) key_map_[code] = action;
        }
    }
}

InputAction InputManager::converter_tecla(SDL_Keycode key) const {
    auto it = key_map_.find(key);
    return it == key_map_.end() ? InputAction::NONE : it->second;
}

InputAction InputManager::converter_botao(SDL_GameControllerButton button) const {
    switch (button) {
        case SDL_CONTROLLER_BUTTON_DPAD_UP: return InputAction::UP;
        case SDL_CONTROLLER_BUTTON_DPAD_DOWN: return InputAction::DOWN;
        case SDL_CONTROLLER_BUTTON_DPAD_LEFT: return InputAction::LEFT;
        case SDL_CONTROLLER_BUTTON_DPAD_RIGHT: return InputAction::RIGHT;
        case SDL_CONTROLLER_BUTTON_A: return InputAction::CONFIRM;
        case SDL_CONTROLLER_BUTTON_B: return InputAction::BACK;
        case SDL_CONTROLLER_BUTTON_X: return InputAction::SQUARE;
        case SDL_CONTROLLER_BUTTON_Y: return InputAction::TRIANGLE;
        case SDL_CONTROLLER_BUTTON_START: return InputAction::OPTIONS;
        case SDL_CONTROLLER_BUTTON_BACK: return InputAction::TOGGLE_OVERLAY;
        case SDL_CONTROLLER_BUTTON_GUIDE: return InputAction::GUIDE;
        case SDL_CONTROLLER_BUTTON_LEFTSHOULDER: return InputAction::L1;
        case SDL_CONTROLLER_BUTTON_RIGHTSHOULDER: return InputAction::R1;
        default: return InputAction::NONE;
    }
}

// Analogico esquerdo: gera acoes de direcao com atraso inicial e repeticao.
void InputManager::poll_held() {
    InputAction d = InputAction::NONE;
    if (controller_) {
        const float ax = SDL_GameControllerGetAxis(controller_, SDL_CONTROLLER_AXIS_LEFTX) / 32767.f;
        const float ay = SDL_GameControllerGetAxis(controller_, SDL_CONTROLLER_AXIS_LEFTY) / 32767.f;
        if (std::fabs(ax) > deadzone_ || std::fabs(ay) > deadzone_) {
            if (std::fabs(ax) > std::fabs(ay)) d = ax > 0 ? InputAction::RIGHT : InputAction::LEFT;
            else d = ay > 0 ? InputAction::DOWN : InputAction::UP;
        }
    }
    const auto now = Clock::now();
    if (d != held_) {
        held_ = d;
        next_repeat_ = now + std::chrono::milliseconds(380);
        if (d != InputAction::NONE) queue_.push_back(d);
    } else if (d != InputAction::NONE && now >= next_repeat_) {
        next_repeat_ = now + std::chrono::milliseconds(90);
        queue_.push_back(d);
    }
}

InputAction InputManager::ler_acao() {
    SDL_Event event;
    while (SDL_PollEvent(&event)) {
        if (tap_ && event.type != SDL_QUIT && tap_(event)) continue;
        switch (event.type) {
            case SDL_QUIT:
                return InputAction::QUIT;

            case SDL_KEYDOWN: {
                const InputAction action = converter_tecla(event.key.keysym.sym);
                // Somente direcoes repetem ao segurar a tecla.
                if (action != InputAction::NONE && (!event.key.repeat || is_direction(action)))
                    queue_.push_back(action);
                break;
            }

            case SDL_CONTROLLERDEVICEADDED:
                abrir_controle();
                break;

            case SDL_CONTROLLERDEVICEREMOVED:
                if (event.cdevice.which == controller_id_) {
                    fechar_controle();
                    abrir_controle();
                }
                break;

            case SDL_CONTROLLERBUTTONDOWN:
                if (event.cbutton.which == controller_id_) {
                    const InputAction action = converter_botao(
                        static_cast<SDL_GameControllerButton>(event.cbutton.button));
                    if (action != InputAction::NONE) queue_.push_back(action);
                }
                break;

            default:
                break;
        }
    }
    poll_held();

    if (queue_.empty()) return InputAction::NONE;
    const InputAction a = queue_.front();
    queue_.pop_front();
    return a;
}

bool InputManager::exit_combo() const {
    if (!controller_) return false;
    auto down = [&](SDL_GameControllerButton b) { return SDL_GameControllerGetButton(controller_, b) != 0; };
    return down(SDL_CONTROLLER_BUTTON_GUIDE) ||
           (down(SDL_CONTROLLER_BUTTON_BACK) && down(SDL_CONTROLLER_BUTTON_START));
}
