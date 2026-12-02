#pragma once
#include <algorithm>
#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <set>
#include <string>

namespace mg {

// Logging goes through one function so Android (logcat) and tests (stderr) can differ.
void logLine(int level, const std::string& msg); // 0 info, 1 warn, 2 error
std::string fmt(const char* f, ...);
#define MG_INFO(...) ::mg::logLine(0, ::mg::fmt(__VA_ARGS__))
#define MG_WARN(...) ::mg::logLine(1, ::mg::fmt(__VA_ARGS__))
#define MG_ERROR(...) ::mg::logLine(2, ::mg::fmt(__VA_ARGS__))

std::string lower(std::string s);

// Easing curves used by MoveSprite (0 = linear; the rest approximate iTween's types).
float ease(int type, float t);

// A value animated over time (engine time in milliseconds).
struct Anim {
    float from = 0, to = 0;
    double t0 = 0, dur = 0;
    int easing = 0;

    float at(double now) const {
        if (dur <= 0 || now >= t0 + dur) return to;
        if (now <= t0) return from;
        return from + (to - from) * ease(easing, (float)((now - t0) / dur));
    }
    void set(float v) { from = to = v; dur = 0; }
    void animate(float target, double now, double ms, int e = 0) {
        from = at(now);
        to = target;
        t0 = now;
        dur = ms > 0 ? ms : 0;
        easing = e;
        if (dur == 0) from = to;
    }
    void animateFrom(float start, float target, double now, double ms, int e = 0) {
        from = start;
        to = target;
        t0 = now;
        dur = ms > 0 ? ms : 0;
        easing = e;
        if (dur == 0) from = to;
    }
    bool running(double now) const { return dur > 0 && now < t0 + dur; }
    double end() const { return t0 + dur; }
    void finish() { from = to; dur = 0; }
};

} // namespace mg
