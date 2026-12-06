#include "system/audio.hpp"

#include <algorithm>
#include <filesystem>

bool AudioManager::init() {
    if (ready_) return true;
    if (SDL_InitSubSystem(SDL_INIT_AUDIO) != 0) return false;
    if (Mix_OpenAudio(44100, MIX_DEFAULT_FORMAT, 2, 1024) != 0) return false;
    ready_ = true;
    set_volume(volume_);
    return true;
}

void AudioManager::shutdown() {
    if (!ready_) return;
    for (auto& [name, chunk] : chunks_)
        if (chunk) Mix_FreeChunk(chunk);
    chunks_.clear();
    Mix_CloseAudio();
    ready_ = false;
}

void AudioManager::set_volume(int v) {
    volume_ = std::clamp(v, 0, 100);
    if (ready_) Mix_Volume(-1, volume_ * MIX_MAX_VOLUME / 100);
}

void AudioManager::play(const std::string& name) {
    if (!ready_ || !ui_sounds_) return;
    auto it = chunks_.find(name);
    if (it == chunks_.end()) {
        const std::string path = "assets/sounds/" + name + ".wav";
        Mix_Chunk* c = std::filesystem::exists(path) ? Mix_LoadWAV(path.c_str()) : nullptr;
        it = chunks_.emplace(name, c).first;  // guarda nullptr para nao tentar de novo
    }
    if (it->second) Mix_PlayChannel(-1, it->second, 0);
}
