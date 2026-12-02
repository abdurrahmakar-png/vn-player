// Scene state: background, 64 numbered layers, the scene transition, film effect and shake.
// Coordinates are script units: the screen is 480 tall, origin at the centre, y down.
// This is pure state; the renderer draws it and the save system serialises it.
#pragma once
#include <array>
#include <string>

#include "util.h"

namespace mg {

constexpr int kLayerCount = 64;
constexpr int kUpperPriority = 32; // layers at or above this survive scene changes

struct Layer {
    bool active = false;
    std::string tex;      // image name as written in the script (e.g. "sprite/re1b_def_a1_")
    std::string prevTex;  // previous image while crossfading to `tex`
    Anim texFade;         // 0 -> 1: prevTex -> tex
    Anim x, y, scale, alpha, angle;
    int priority = 0;
    bool centered = true; // bustshots are centred on (x, y); sprites at x/y != 0 use the top-left
    int shader = 0;       // 3 = multiply
    // Masked fade ("WithFiltering"): alpha follows a grayscale mask image.
    std::string mask;
    float maskFuzz = 0.45f;
    bool maskFadeIn = true;
    Anim maskRange;
    bool removeWhenDone = false; // fading out: deactivate once the fade ends
    std::string filter;          // ModSetLayerFilter: "none", "grayscale", "night", "r,g,b", ...
    int filterAlpha = 256;
    // 07th-Mod lip-sync: the character drawn here and its sprite prefix (+ "0"/"1"/"2").
    int lipChar = -1;
    std::string lipPrefix;

    void reset() { *this = Layer(); }
};

struct Transition {
    bool active = false;
    std::string mask; // empty = plain crossfade
    float fuzz = 0.45f;
    Anim progress;    // 0 -> 1
    int serial = 0;   // bumps on every new transition; the renderer snapshots the old frame then
};

struct Film {
    bool active = false;
    int type = 0; // 0/1 colour mix, 2 drain colour, 3 negative, 10 h-blur, 12 blur
    int r = 0, g = 0, b = 0;
    int style = 0;
    Anim power;   // 0..1
    bool removeWhenDone = false;
};

struct Shake {
    bool active = false;
    int vector = 0;     // 0 x, 2 y, 1/3 diagonals, 4 random
    float level = 0;    // amplitude in script units
    double period = 0;  // ms per swing
    int loops = 0;      // 0 = until stopped
    float attenuation = 0;
    double t0 = 0;
    double end() const { return loops > 0 ? t0 + period * 2 * loops : 1e300; }
};

class Scene {
public:
    Layer bg;
    std::array<Layer, kLayerCount> layers;
    Layer face;
    Transition transition;
    Film film;
    Shake shake;
    Anim windowAlpha; // text window visibility (DisableWindow fades it out)

    Scene();

    // Latest end time of everything animating; commands with "wait" block until then.
    double endTime() const;
    bool busy(double now) const { return now < endTime(); }
    void finishAll(double now); // a click skips all running animations
    void update(double now);    // retire finished fades / transitions

    // --- operations used by the commands ---
    void drawScene(const std::string& image, const std::string& mask, float fuzz, double now, double ms);
    void drawBg(const std::string& image, double now, double ms);
    void drawLayer(int layer, const std::string& image, float x, float y, float z, bool move, float ox,
                   float oy, float oz, int priority, int shader, double now, double ms, bool centered,
                   float targetAlpha = 1.0f);
    void drawLayerMasked(int layer, const std::string& image, const std::string& mask, float fuzz, float x,
                         float y, float z, bool move, float ox, float oy, float oz, int priority, double now,
                         double ms, bool centered);
    void moveLayer(int layer, const std::string& image, float x, float y, float z, float angle, float alpha,
                   int easing, double now, double ms, bool setAlpha);
    void fadeLayer(int layer, double now, double ms);
    void fadeLayerMasked(int layer, const std::string& mask, float fuzz, double now, double ms);
    void fadeAllBustshots(double now, double ms);
    void drawFilm(int type, int r, int g, int b, float power, int style, double now, double ms);
    void fadeFilm(double now, double ms);
    void startShake(int vector, float level, double period, int loops, float attenuation, double now);
    void stopShake();
    // Shake offset at `now`, in script units.
    void shakeOffset(double now, float& dx, float& dy) const;

    Layer* layer(int i) { return i >= 0 && i < kLayerCount ? &layers[i] : nullptr; }

private:
    static float zToScale(float z) { return 1.0f - z / 400.0f; }
};

} // namespace mg
