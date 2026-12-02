#include "scene.h"

#include <random>

namespace mg {

Scene::Scene() {
    bg.active = true;
    bg.tex = "black";
    bg.alpha.set(1);
    bg.scale.set(1);
    windowAlpha.set(1);
}

static double maxEnd(const Layer& l) {
    double e = 0;
    for (const Anim* a : {&l.texFade, &l.x, &l.y, &l.scale, &l.alpha, &l.angle, &l.maskRange})
        if (a->dur > 0) e = std::max(e, a->end());
    return e;
}

double Scene::endTime() const {
    double e = maxEnd(bg);
    for (auto& l : layers)
        if (l.active) e = std::max(e, maxEnd(l));
    if (face.active) e = std::max(e, maxEnd(face));
    if (transition.active) e = std::max(e, transition.progress.end());
    if (film.active && film.power.dur > 0) e = std::max(e, film.power.end());
    if (shake.active && shake.loops > 0) e = std::max(e, shake.end());
    if (windowAlpha.dur > 0) e = std::max(e, windowAlpha.end());
    return e;
}

static void finishLayer(Layer& l) {
    for (Anim* a : {&l.texFade, &l.x, &l.y, &l.scale, &l.alpha, &l.angle, &l.maskRange}) a->finish();
}

void Scene::finishAll(double now) {
    finishLayer(bg);
    for (auto& l : layers) finishLayer(l);
    finishLayer(face);
    transition.progress.finish();
    film.power.finish();
    windowAlpha.finish();
    if (shake.active && shake.loops > 0) shake.active = false;
    update(now);
}

static void retire(Layer& l, double now) {
    if (!l.active) return;
    if (l.texFade.dur == 0 || !l.texFade.running(now)) l.prevTex.clear();
    if (l.removeWhenDone && !l.alpha.running(now) && !l.maskRange.running(now)) l.reset();
    else if (!l.maskRange.running(now) && l.maskFadeIn) l.mask.clear();
}

void Scene::update(double now) {
    retire(bg, now);
    for (auto& l : layers) retire(l, now);
    retire(face, now);
    if (transition.active && !transition.progress.running(now)) transition.active = false;
    if (film.active && film.removeWhenDone && !film.power.running(now)) film = Film();
    if (shake.active && shake.loops > 0 && now >= shake.end()) shake.active = false;
}

void Scene::drawScene(const std::string& image, const std::string& mask, float fuzz, double now, double ms) {
    // The renderer keeps a snapshot of the old frame and blends to the new scene; the new scene
    // has only the new background plus the "upper" layers that survive scene changes.
    transition.active = ms > 0;
    transition.mask = mask;
    transition.fuzz = fuzz;
    transition.progress.animateFrom(0, 1, now, ms);
    transition.serial++;
    bg.reset();
    bg.active = true;
    bg.tex = image;
    bg.alpha.set(1);
    bg.scale.set(1);
    for (auto& l : layers)
        if (l.active && l.priority < kUpperPriority) l.reset();
    face.reset();
}

void Scene::drawBg(const std::string& image, double now, double ms) {
    bg.active = true;
    bg.prevTex = bg.tex;
    bg.tex = image;
    bg.texFade.animateFrom(0, 1, now, ms);
    if (ms <= 0) bg.prevTex.clear();
}

void Scene::drawLayer(int i, const std::string& image, float x, float y, float z, bool move, float ox, float oy,
                      float oz, int priority, int shader, double now, double ms, bool centered,
                      float targetAlpha) {
    Layer* l = layer(i);
    if (!l) return;
    bool had = l->active && !l->tex.empty() && !l->removeWhenDone;
    std::string filter = l->filter;
    int filterAlpha = l->filterAlpha;
    int lipChar = l->lipChar;
    std::string lipPrefix = l->lipPrefix;
    std::string prev = l->tex;
    float prevAlpha = had ? l->alpha.at(now) : 0;
    l->reset();
    l->active = true;
    l->filter = filter;
    l->filterAlpha = filterAlpha;
    l->lipChar = lipChar;
    l->lipPrefix = lipPrefix;
    l->tex = image;
    l->priority = priority > 0 ? priority : i;
    l->shader = shader;
    l->centered = centered;
    l->angle.set(0);
    if (move) {
        l->x.animateFrom(ox, x, now, ms);
        l->y.animateFrom(oy, y, now, ms);
        l->scale.animateFrom(zToScale(oz), zToScale(z), now, ms);
    } else {
        l->x.set(x);
        l->y.set(y);
        l->scale.set(zToScale(z));
    }
    if (had) {
        // Redrawing an occupied layer crossfades old image -> new image.
        l->prevTex = prev;
        l->texFade.animateFrom(0, 1, now, ms);
        l->alpha.animateFrom(prevAlpha, targetAlpha, now, ms);
        if (ms <= 0) l->prevTex.clear();
    } else {
        l->alpha.animateFrom(0, targetAlpha, now, ms);
    }
}

void Scene::drawLayerMasked(int i, const std::string& image, const std::string& mask, float fuzz, float x, float y,
                            float z, bool move, float ox, float oy, float oz, int priority, double now, double ms,
                            bool centered) {
    drawLayer(i, image, x, y, z, move, ox, oy, oz, priority, 0, now, 0, centered);
    Layer* l = layer(i);
    if (!l) return;
    if (move) {
        l->x.animateFrom(ox, x, now, ms);
        l->y.animateFrom(oy, y, now, ms);
    }
    l->alpha.set(1);
    l->mask = mask;
    l->maskFuzz = fuzz;
    l->maskFadeIn = true;
    l->maskRange.animateFrom(0, 1, now, ms);
}

void Scene::moveLayer(int i, const std::string& image, float x, float y, float z, float angle, float alpha,
                      int easing, double now, double ms, bool setAlpha) {
    Layer* l = layer(i);
    if (!l || !l->active) return;
    if (!image.empty() && image != l->tex) {
        l->prevTex = l->tex;
        l->tex = image;
        l->texFade.animateFrom(0, 1, now, ms);
    }
    l->x.animate(x, now, ms, easing);
    l->y.animate(y, now, ms, easing);
    l->scale.animate(zToScale(z), now, ms, easing);
    l->angle.animate(angle, now, ms, easing);
    if (setAlpha) l->alpha.animate(alpha, now, ms, easing);
}

void Scene::fadeLayer(int i, double now, double ms) {
    Layer* l = layer(i);
    if (!l || !l->active) return;
    l->alpha.animate(0, now, ms);
    l->removeWhenDone = true;
    if (ms <= 0) l->reset();
}

void Scene::fadeLayerMasked(int i, const std::string& mask, float fuzz, double now, double ms) {
    Layer* l = layer(i);
    if (!l || !l->active) return;
    l->mask = mask;
    l->maskFuzz = fuzz;
    l->maskFadeIn = false;
    l->maskRange.animateFrom(0, 1, now, ms);
    l->removeWhenDone = true;
    if (ms <= 0) l->reset();
}

void Scene::fadeAllBustshots(double now, double ms) {
    for (int i = 1; i <= 19; i++) fadeLayer(i, now, ms);
}

void Scene::drawFilm(int type, int r, int g, int b, float power, int style, double now, double ms) {
    float start = film.active ? film.power.at(now) : 0;
    film.active = true;
    film.removeWhenDone = false;
    film.type = type;
    film.r = r;
    film.g = g;
    film.b = b;
    film.style = style;
    film.power.animateFrom(start, power, now, ms);
}

void Scene::fadeFilm(double now, double ms) {
    if (!film.active) return;
    film.power.animate(0, now, ms);
    film.removeWhenDone = true;
    if (ms <= 0) film = Film();
}

void Scene::startShake(int vector, float level, double period, int loops, float attenuation, double now) {
    shake.active = level > 0 && period > 0;
    shake.vector = vector;
    shake.level = level;
    shake.period = period;
    shake.loops = loops;
    shake.attenuation = attenuation;
    shake.t0 = now;
}

void Scene::stopShake() { shake.active = false; }

void Scene::shakeOffset(double now, float& dx, float& dy) const {
    dx = dy = 0;
    if (!shake.active || now >= shake.end()) return;
    double t = (now - shake.t0) / shake.period; // swings elapsed
    int swing = (int)t;
    float amp = shake.level * std::pow(1.0f - shake.attenuation / 100.0f, (float)swing);
    float s = (float)std::sin(t * 3.14159265);   // one swing = half a sine period
    switch (shake.vector) {
    case 0: dx = amp * s; break;
    case 2: dy = amp * s; break;
    case 1: dx = amp * s; dy = amp * s; break;
    case 3: dx = amp * s; dy = -amp * s; break;
    default: {
        std::minstd_rand r((unsigned)swing * 2654435761u);
        float a = (float)(r() % 628) / 100.0f;
        dx = amp * s * std::cos(a);
        dy = amp * s * std::sin(a);
    }
    }
}

} // namespace mg
