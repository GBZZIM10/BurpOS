#pragma once
// audio.hpp - efeitos sonoros da interface via SDL2_mixer.
// Procura assets/sounds/<nome>.wav (move, confirm, back, notify, boot). Arquivo
// ausente = silencio, nunca erro.

#include <string>
#include <unordered_map>

#include <SDL2/SDL.h>
#include <SDL2/SDL_mixer.h>

class AudioManager {
public:
    ~AudioManager() { shutdown(); }
    bool init();
    void shutdown();
    void play(const std::string& name);

    int volume() const { return volume_; }  // 0..100
    void set_volume(int v);
    bool ui_sounds() const { return ui_sounds_; }
    void set_ui_sounds(bool on) { ui_sounds_ = on; }
    bool ready() const { return ready_; }

private:
    bool ready_ = false;
    bool ui_sounds_ = true;
    int volume_ = 70;
    std::unordered_map<std::string, Mix_Chunk*> chunks_;
};
