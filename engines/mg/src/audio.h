// Audio channels as the scripts see them, on top of a playback backend (SDL_mixer on the
// device, a silent backend in tests). Slots: BGM 0-5, voice 6-13, SE 14-21, system 22-23.
#pragma once
#include <memory>
#include <string>

namespace mg {

constexpr int kBgmBase = 0, kBgmCount = 6;
constexpr int kVoiceBase = 6, kVoiceCount = 8;
constexpr int kSeBase = 14, kSeCount = 8;
constexpr int kSlotCount = 24;

class AudioBackend {
public:
    virtual ~AudioBackend() = default;
    // `path` may be empty (file missing): the backend should treat the slot as silent/stopped.
    virtual void play(int slot, const std::string& path, float volume, bool loop, double fadeInMs) = 0;
    virtual void stop(int slot, double fadeOutMs) = 0;
    virtual void setVolume(int slot, float volume, double ms) = 0;
    virtual bool playing(int slot) = 0;
    // Current loudness 0..1 of the slot, for lip-sync.
    virtual float level(int slot) = 0;
};

class SilentAudio : public AudioBackend {
public:
    void play(int, const std::string&, float, bool, double) override {}
    void stop(int, double) override {}
    void setVolume(int, float, double) override {}
    bool playing(int) override { return false; }
    float level(int) override { return 0; }
};

// What is playing where; this is what saves store and what volume changes are applied to.
struct SlotState {
    std::string name;  // script name of the track ("" = nothing)
    std::string path;  // resolved file
    int scriptVolume = 0; // 0..128 (can exceed)
    bool loop = false;
};

} // namespace mg
