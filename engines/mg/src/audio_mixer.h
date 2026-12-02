// SDL_mixer playback. BGM streams through Mix_Music (decoding whole tracks up front would stall
// the game), so only one BGM slot sounds at a time, which is what the scripts do in practice.
// Voices and sound effects are chunks on their own mixer channels; a channel effect measures
// voice loudness for lip-sync.
#pragma once
#include <SDL_mixer.h>

#include <atomic>

#include "audio.h"

namespace mg {

class MixerAudio : public AudioBackend {
public:
    MixerAudio();
    ~MixerAudio() override;
    void play(int slot, const std::string& path, float volume, bool loop, double fadeInMs) override;
    void stop(int slot, double fadeOutMs) override;
    void setVolume(int slot, float volume, double ms) override;
    bool playing(int slot) override;
    float level(int slot) override;
    void pauseAll(bool paused);

private:
    static bool isBgm(int slot) { return slot >= kBgmBase && slot < kBgmBase + kBgmCount; }
    Mix_Chunk* chunks_[kSlotCount] = {};
    Mix_Music* music_ = nullptr;
    int musicSlot_ = -1;
};

} // namespace mg
