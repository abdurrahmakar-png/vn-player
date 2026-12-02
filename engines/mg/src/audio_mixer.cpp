#include "audio_mixer.h"

#include <algorithm>
#include <cmath>
#include <cstdint>

#include "util.h"

namespace mg {
namespace {

std::atomic<float> gLevel[kSlotCount];

// Runs on the audio thread for voice channels: remembers the peak of each buffer (0..1).
void measure(int chan, void* stream, int len, void* udata) {
    int slot = (int)(intptr_t)udata;
    const int16_t* s = static_cast<const int16_t*>(stream);
    int n = len / 2, peak = 0;
    for (int i = 0; i < n; i += 2) peak = std::max(peak, std::abs((int)s[i]));
    gLevel[slot].store(peak / 32768.0f, std::memory_order_relaxed);
}

void done(int, void* udata) { gLevel[(int)(intptr_t)udata].store(0, std::memory_order_relaxed); }

} // namespace

MixerAudio::MixerAudio() {
    for (auto& l : gLevel) l.store(0);
}

MixerAudio::~MixerAudio() {
    Mix_HaltChannel(-1);
    Mix_HaltMusic();
    for (auto& c : chunks_) if (c) Mix_FreeChunk(c);
    if (music_) Mix_FreeMusic(music_);
}

void MixerAudio::play(int slot, const std::string& path, float volume, bool loop, double fadeInMs) {
    if (slot < 0 || slot >= kSlotCount) return;
    if (isBgm(slot)) {
        Mix_HaltMusic();
        if (music_) { Mix_FreeMusic(music_); music_ = nullptr; }
        musicSlot_ = -1;
        if (path.empty()) return;
        music_ = Mix_LoadMUS(path.c_str());
        if (!music_) { MG_WARN("Cannot play %s: %s", path.c_str(), Mix_GetError()); return; }
        Mix_VolumeMusic((int)std::lround(std::clamp(volume, 0.0f, 1.0f) * MIX_MAX_VOLUME));
        if (fadeInMs > 0) Mix_FadeInMusic(music_, loop ? -1 : 1, (int)fadeInMs);
        else Mix_PlayMusic(music_, loop ? -1 : 1);
        musicSlot_ = slot;
        return;
    }
    Mix_HaltChannel(slot);
    if (chunks_[slot]) { Mix_FreeChunk(chunks_[slot]); chunks_[slot] = nullptr; }
    if (path.empty()) return;
    chunks_[slot] = Mix_LoadWAV(path.c_str());
    if (!chunks_[slot]) { MG_WARN("Cannot play %s: %s", path.c_str(), Mix_GetError()); return; }
    Mix_Volume(slot, (int)std::lround(std::clamp(volume, 0.0f, 1.0f) * MIX_MAX_VOLUME));
    if (fadeInMs > 0) Mix_FadeInChannel(slot, chunks_[slot], loop ? -1 : 0, (int)fadeInMs);
    else Mix_PlayChannel(slot, chunks_[slot], loop ? -1 : 0);
    if (slot >= kVoiceBase && slot < kVoiceBase + kVoiceCount)
        Mix_RegisterEffect(slot, measure, done, (void*)(intptr_t)slot); // removed when the channel ends
}

void MixerAudio::stop(int slot, double fadeOutMs) {
    if (isBgm(slot)) {
        if (slot != musicSlot_) return;
        if (fadeOutMs > 0) Mix_FadeOutMusic((int)fadeOutMs);
        else Mix_HaltMusic();
        musicSlot_ = -1;
        return;
    }
    if (slot < 0 || slot >= kSlotCount) return;
    if (fadeOutMs > 0) Mix_FadeOutChannel(slot, (int)fadeOutMs);
    else Mix_HaltChannel(slot);
}

void MixerAudio::setVolume(int slot, float volume, double) {
    int v = (int)std::lround(std::clamp(volume, 0.0f, 1.0f) * MIX_MAX_VOLUME);
    if (isBgm(slot)) { if (slot == musicSlot_) Mix_VolumeMusic(v); return; }
    if (slot >= 0 && slot < kSlotCount) Mix_Volume(slot, v);
}

bool MixerAudio::playing(int slot) {
    if (isBgm(slot)) return slot == musicSlot_ && Mix_PlayingMusic();
    return slot >= 0 && slot < kSlotCount && Mix_Playing(slot);
}

float MixerAudio::level(int slot) {
    return slot >= 0 && slot < kSlotCount && playing(slot) ? gLevel[slot].load(std::memory_order_relaxed) : 0;
}

void MixerAudio::pauseAll(bool paused) {
    if (paused) { Mix_Pause(-1); Mix_PauseMusic(); }
    else { Mix_Resume(-1); Mix_ResumeMusic(); }
}

} // namespace mg
