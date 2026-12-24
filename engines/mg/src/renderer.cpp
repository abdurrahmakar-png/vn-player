#include "renderer.h"

#include <SDL_image.h>

#include <algorithm>
#include <cmath>
#include <cstring>
#include <sstream>
#include <vector>

#include "util.h"

namespace mg {
namespace {

const char* kVertex = R"(
attribute vec2 aPos;
attribute vec2 aUv;
attribute vec2 aMuv;
varying vec2 vUv;
varying vec2 vMuv;
void main() { vUv = aUv; vMuv = aMuv; gl_Position = vec4(aPos, 0.0, 1.0); }
)";

// uMode: 0 textured, 1 textured with mask fade, 2 composite (old->new + film), 3 multiply.
const char* kFragment = R"(
precision mediump float;
varying vec2 vUv;
varying vec2 vMuv;
uniform sampler2D uTex;
uniform sampler2D uMask;
uniform sampler2D uOld;
uniform vec4 uColor;
uniform float uMode;
uniform float uRange;
uniform float uFuzz;
uniform float uFadeIn;
uniform float uUseMask;
uniform float uFilmType;
uniform float uFilmPower;
uniform vec3 uFilmColor;
float maskAlpha() {
    float m = texture2D(uMask, vMuv).r;
    return clamp((uRange * (1.0 + uFuzz) - m) / uFuzz, 0.0, 1.0);
}
void main() {
    vec4 c = texture2D(uTex, vUv);
    if (uMode < 0.5) {
        gl_FragColor = c * uColor;
    } else if (uMode < 1.5) {
        float a = maskAlpha();
        if (uFadeIn < 0.5) a = 1.0 - a;
        gl_FragColor = vec4(c.rgb, c.a * a) * uColor;
    } else if (uMode < 2.5) {
        vec4 o = texture2D(uOld, vUv);
        float a = uUseMask > 0.5 ? maskAlpha() : uRange;
        vec3 col = mix(o.rgb, c.rgb, a);
        if (uFilmType > -0.5) {
            float lum = dot(col, vec3(0.299, 0.587, 0.114));
            vec3 target = col;
            if (uFilmType < 1.5) target = lum * uFilmColor;      // tinted monochrome (sepia etc.)
            else if (uFilmType < 2.5) target = vec3(lum);         // drain colour
            else if (uFilmType < 3.5) target = vec3(1.0) - col;   // negative
            col = mix(col, target, uFilmPower);
        }
        gl_FragColor = vec4(col, 1.0);
    } else {
        vec4 p = c * uColor;
        gl_FragColor = vec4(p.rgb * p.a, p.a);
    }
}
)";

GLuint compile(GL& gl, GLenum type, const char* src, std::string& err) {
    GLuint s = gl.glCreateShader(type);
    gl.glShaderSource(s, 1, &src, nullptr);
    gl.glCompileShader(s);
    GLint ok = 0;
    gl.glGetShaderiv(s, GL_COMPILE_STATUS, &ok);
    if (!ok) {
        char log[1024];
        gl.glGetShaderInfoLog(s, sizeof log, nullptr, log);
        err = std::string("shader: ") + log;
        return 0;
    }
    return s;
}

// 3x3 colour matrices (/256) of the 07th-Mod layer filters.
bool filterMatrix(const std::string& f, int m[9]) {
    static const std::map<std::string, std::vector<int>> named = {
        {"grayscale", {55, 185, 18, 55, 185, 18, 55, 185, 18}},
        {"flashback", {117, 127, 39, 58, 171, 20, 69, 107, 40}},
        {"night", {222, 0, 0, 0, 222, 0, 0, 0, 256}},
        {"sunset", {250, 0, 0, 0, 210, 0, 0, 0, 180}},
    };
    std::string l = lower(f);
    if (l.empty() || l == "none") return false;
    auto it = named.find(l);
    if (it != named.end()) { std::copy(it->second.begin(), it->second.end(), m); return true; }
    std::vector<int> v;
    std::stringstream ss(l);
    std::string p;
    while (std::getline(ss, p, ',')) v.push_back(std::atoi(p.c_str()));
    if (v.size() == 3) { int d[9] = {v[0], 0, 0, 0, v[1], 0, 0, 0, v[2]}; std::copy(d, d + 9, m); return true; }
    if (v.size() >= 9) { std::copy(v.begin(), v.begin() + 9, m); return true; }
    return false;
}

} // namespace

bool Renderer::init(std::string& err) {
    if (const char* missing = gl.load()) { err = std::string("OpenGL ES function missing: ") + missing; return false; }
    GLuint vs = compile(gl, GL_VERTEX_SHADER, kVertex, err);
    if (!vs) return false;
    GLuint fs = compile(gl, GL_FRAGMENT_SHADER, kFragment, err);
    if (!fs) return false;
    prog_ = gl.glCreateProgram();
    gl.glAttachShader(prog_, vs);
    gl.glAttachShader(prog_, fs);
    gl.glBindAttribLocation(prog_, 0, "aPos");
    gl.glBindAttribLocation(prog_, 1, "aUv");
    gl.glBindAttribLocation(prog_, 2, "aMuv");
    gl.glLinkProgram(prog_);
    GLint ok = 0;
    gl.glGetProgramiv(prog_, GL_LINK_STATUS, &ok);
    if (!ok) {
        char log[1024];
        gl.glGetProgramInfoLog(prog_, sizeof log, nullptr, log);
        err = std::string("link: ") + log;
        return false;
    }
    gl.glDeleteShader(vs);
    gl.glDeleteShader(fs);
    gl.glUseProgram(prog_);
    uTex_ = gl.glGetUniformLocation(prog_, "uTex");
    uMask_ = gl.glGetUniformLocation(prog_, "uMask");
    uOld_ = gl.glGetUniformLocation(prog_, "uOld");
    uColor_ = gl.glGetUniformLocation(prog_, "uColor");
    uMode_ = gl.glGetUniformLocation(prog_, "uMode");
    uRange_ = gl.glGetUniformLocation(prog_, "uRange");
    uFuzz_ = gl.glGetUniformLocation(prog_, "uFuzz");
    uFadeIn_ = gl.glGetUniformLocation(prog_, "uFadeIn");
    uUseMask_ = gl.glGetUniformLocation(prog_, "uUseMask");
    uFilmType_ = gl.glGetUniformLocation(prog_, "uFilmType");
    uFilmPower_ = gl.glGetUniformLocation(prog_, "uFilmPower");
    uFilmColor_ = gl.glGetUniformLocation(prog_, "uFilmColor");
    gl.glUniform1i(uTex_, 0);
    gl.glUniform1i(uMask_, 1);
    gl.glUniform1i(uOld_, 2);
    gl.glGenBuffers(1, &vbo_);
    gl.glBindBuffer(GL_ARRAY_BUFFER, vbo_);
    for (GLuint a = 0; a < 3; a++) {
        gl.glEnableVertexAttribArray(a);
        gl.glVertexAttribPointer(a, 2, GL_FLOAT, GL_FALSE, 6 * sizeof(float), (void*)(a * 2 * sizeof(float)));
    }
    uint32_t px = 0xFFFFFFFF;
    gl.glGenTextures(1, &white_);
    gl.glBindTexture(GL_TEXTURE_2D, white_);
    gl.glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    gl.glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    gl.glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, 1, 1, 0, GL_RGBA, GL_UNSIGNED_BYTE, &px);
    gl.glEnable(GL_BLEND);
    return true;
}

void Renderer::shutdown() {
    font.close();
    for (auto& [k, t] : textures_) if (t.id) gl.glDeleteTextures(1, &t.id);
    textures_.clear();
}

void Renderer::resize(int w, int h, float aspectW) {
    winW_ = std::max(1, w);
    winH_ = std::max(1, h);
    // The scene is rendered at the game's aspect ratio (largest size that fits the window) and
    // stretched over the whole window by the composite pass, so there are no black bars.
    float gw = (float)winW_, gh = gw / aspectW;
    if (gh > winH_) { gh = (float)winH_; gw = gh * aspectW; }
    sceneW_ = std::max(1, (int)gw);
    sceneH_ = std::max(1, (int)gh);
    gameX_ = gameY_ = 0;
    gameW_ = (float)winW_;
    gameH_ = (float)winH_;
    uiScale_ = gameH_ / 720.0f;
    uiW_ = gameW_ / uiScale_;
    baseUiW_ = 720.0f * aspectW;
}

bool Renderer::windowToUi(float x, float y, float& ux, float& uy) const {
    ux = (x - gameX_) / uiScale_;
    uy = (y - gameY_) / uiScale_;
    return ux >= 0 && uy >= 0 && ux <= uiW_ && uy <= 720;
}

void Renderer::ensureFbo(Fbo& f, int w, int h) {
    if (f.fb && f.w == w && f.h == h) return;
    if (f.fb) { gl.glDeleteFramebuffers(1, &f.fb); gl.glDeleteTextures(1, &f.tex); }
    gl.glGenTextures(1, &f.tex);
    gl.glBindTexture(GL_TEXTURE_2D, f.tex);
    gl.glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    gl.glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    gl.glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    gl.glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    gl.glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
    gl.glGenFramebuffers(1, &f.fb);
    gl.glBindFramebuffer(GL_FRAMEBUFFER, f.fb);
    gl.glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, f.tex, 0);
    gl.glClearColor(0, 0, 0, 1);
    gl.glClear(GL_COLOR_BUFFER_BIT);
    f.w = w;
    f.h = h;
}

void Renderer::bindTarget(GLuint fb, int w, int h) {
    gl.glBindFramebuffer(GL_FRAMEBUFFER, fb);
    gl.glViewport(0, 0, w, h);
    targetW_ = w;
    targetH_ = h;
}

void Renderer::use(int mode) { gl.glUniform1f(uMode_, (float)mode); }

void Renderer::quad(GLuint tex, const float* pts, const float* uv, float r, float g, float b, float a) {
    float v[24];
    static const float muv[8] = {0, 0, 1, 0, 1, 1, 0, 1};
    for (int i = 0; i < 4; i++) {
        v[i * 6 + 0] = pts[i * 2] / targetW_ * 2 - 1;
        v[i * 6 + 1] = 1 - pts[i * 2 + 1] / targetH_ * 2;
        v[i * 6 + 2] = uv[i * 2];
        v[i * 6 + 3] = uv[i * 2 + 1];
        v[i * 6 + 4] = muv[i * 2];
        v[i * 6 + 5] = muv[i * 2 + 1];
    }
    gl.glActiveTexture(GL_TEXTURE0);
    gl.glBindTexture(GL_TEXTURE_2D, tex);
    gl.glUniform4f(uColor_, r, g, b, a);
    gl.glBufferData(GL_ARRAY_BUFFER, sizeof v, v, GL_STREAM_DRAW);
    gl.glDrawArrays(GL_TRIANGLE_FAN, 0, 4);
}

void Renderer::beginFrame() {
    frame_++;
    gl.glUseProgram(prog_);
    gl.glBindBuffer(GL_ARRAY_BUFFER, vbo_);
}

// ---------------------------------------------------------------- textures

Texture* Renderer::placeholder(const std::string& name, bool background) {
    std::string key = std::string(background ? "#placeholder-bg:" : "#placeholder:") + name;
    auto it = textures_.find(key);
    if (it != textures_.end()) return &it->second;
    // Solid colours the scripts use by name.
    uint32_t c = 0x303030FF;
    std::string l = lower(name);
    if (l == "black") c = 0x000000FF;
    else if (l == "white") c = 0xFFFFFFFF;
    else if (l == "red") c = 0xFF0000FF;
    else if (l.find("mask") != std::string::npos || l.size() <= 2) c = 0x808080FF;
    else if (!background) c = 0x4060A0A0;
    uint8_t px[4] = {(uint8_t)(c >> 24), (uint8_t)(c >> 16), (uint8_t)(c >> 8), (uint8_t)c};
    Texture t;
    t.placeholder = true;
    gl.glGenTextures(1, &t.id);
    gl.glBindTexture(GL_TEXTURE_2D, t.id);
    gl.glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    gl.glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    gl.glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, 1, 1, 0, GL_RGBA, GL_UNSIGNED_BYTE, px);
    t.w = background ? 854 : 300;
    t.h = 480;
    return &(textures_[key] = t);
}

Texture* Renderer::image(Game& g, const std::string& name, const std::string& filter, int filterAlpha) {
    if (name.empty()) return nullptr;
    int m[9];
    bool filtered = filterMatrix(filter, m);
    std::string key = lower(name) + (filtered ? "|" + lower(filter) : "") + (g.english() ? "" : "|j");
    auto it = textures_.find(key);
    if (it != textures_.end()) { it->second.lastFrame = frame_; return &it->second; }

    g.assets.artset = g.flags.getGlobal("GArtStyle");
    std::string path = g.assets.findImage(name, !g.english());
    SDL_Surface* raw = path.empty() ? nullptr : IMG_Load(path.c_str());
    if (!raw) {
        if (!path.empty()) MG_WARN("Cannot load %s: %s", path.c_str(), IMG_GetError());
        Texture* p = placeholder(name, false);
        textures_[key] = *p; // shares the GL texture; never deleted separately
        textures_[key].lastFrame = frame_;
        textures_[key].bytes = 0;
        return &textures_[key];
    }
    SDL_Surface* s = SDL_ConvertSurfaceFormat(raw, SDL_PIXELFORMAT_ABGR8888, 0); // RGBA byte order
    SDL_FreeSurface(raw);
    if (!s) return placeholder(name, false);
    SDL_LockSurface(s);
    std::vector<uint8_t> px((size_t)s->w * s->h * 4);
    for (int y = 0; y < s->h; y++)
        memcpy(&px[(size_t)y * s->w * 4], (uint8_t*)s->pixels + (size_t)y * s->pitch, (size_t)s->w * 4);
    SDL_UnlockSurface(s);
    if (filtered) {
        for (size_t i = 0; i < px.size(); i += 4) {
            int r = px[i], gg = px[i + 1], b = px[i + 2];
            px[i] = (uint8_t)std::min(255, (r * m[0] + gg * m[1] + b * m[2]) / 256);
            px[i + 1] = (uint8_t)std::min(255, (r * m[3] + gg * m[4] + b * m[5]) / 256);
            px[i + 2] = (uint8_t)std::min(255, (r * m[6] + gg * m[7] + b * m[8]) / 256);
            px[i + 3] = (uint8_t)std::min(255, px[i + 3] * filterAlpha / 256);
        }
    }
    Texture t;
    t.w = s->w;
    t.h = s->h;
    t.bytes = px.size();
    t.lastFrame = frame_;
    SDL_FreeSurface(s);
    gl.glGenTextures(1, &t.id);
    gl.glBindTexture(GL_TEXTURE_2D, t.id);
    gl.glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    gl.glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    gl.glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    gl.glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    gl.glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
    gl.glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, t.w, t.h, 0, GL_RGBA, GL_UNSIGNED_BYTE, px.data());
    textureBytes_ += t.bytes;
    evict();
    return &(textures_[key] = t);
}

void Renderer::evict() {
    const size_t limit = 220u << 20; // keep GPU memory use reasonable on phones
    while (textureBytes_ > limit) {
        auto victim = textures_.end();
        for (auto it = textures_.begin(); it != textures_.end(); ++it)
            if (it->second.bytes > 0 && it->second.lastFrame + 1 < frame_ &&
                (victim == textures_.end() || it->second.lastFrame < victim->second.lastFrame))
                victim = it;
        if (victim == textures_.end()) break;
        gl.glDeleteTextures(1, &victim->second.id);
        textureBytes_ -= victim->second.bytes;
        textures_.erase(victim);
    }
}

// ---------------------------------------------------------------- scene

void Renderer::drawLayer(Game& g, const Layer& l, bool isBg, float shakeX, float shakeY) {
    double now = g.now();
    float alpha = l.alpha.at(now);
    if (!l.active || alpha <= 0.001f) return;
    float s = targetH_ / 480.0f; // script unit -> pixels
    float x = l.x.at(now), y = l.y.at(now), sc = l.scale.at(now), ang = l.angle.at(now);
    float fade = l.prevTex.empty() ? 1.0f : l.texFade.at(now);

    auto draw = [&](const std::string& name, float a) {
        if (a <= 0.001f) return;
        Texture* t = image(g, name, l.filter, l.filterAlpha);
        if (!t) return;
        if (t->placeholder && isBg) t = placeholder(name, true);
        // Height is clamped to 480 units, width keeps the aspect ratio.
        float hu = (float)std::clamp(t->h, 1, 480);
        float wu = t->w * hu / t->h;
        float w = wu * sc * s, h = hu * sc * s;
        float cx = targetW_ / 2.0f + (x + shakeX) * s, cy = targetH_ / 2.0f + (y + shakeY) * s;
        float pts[8];
        if (l.centered || isBg) {
            float c[8] = {-w / 2, -h / 2, w / 2, -h / 2, w / 2, h / 2, -w / 2, h / 2};
            std::copy(c, c + 8, pts);
        } else {
            float c[8] = {0, 0, w, 0, w, h, 0, h};
            std::copy(c, c + 8, pts);
        }
        float rad = -ang * 3.14159265f / 180.0f, cs = std::cos(rad), sn = std::sin(rad);
        for (int i = 0; i < 4; i++) {
            float px0 = pts[i * 2], py0 = pts[i * 2 + 1];
            pts[i * 2] = cx + px0 * cs - py0 * sn;
            pts[i * 2 + 1] = cy + px0 * sn + py0 * cs;
        }
        static const float uv[8] = {0, 0, 1, 0, 1, 1, 0, 1};
        if (t->placeholder) {
            std::string ln = lower(name);
            if (ln != "black" && ln != "white" && ln != "red")
                placeholderLabels_.push_back({name, {(pts[0] + pts[4]) / 2, (pts[1] + pts[5]) / 2}});
        }
        bool masked = !l.mask.empty() && l.maskRange.dur > 0;
        if (masked) {
            Texture* mt = image(g, l.mask);
            use(1);
            gl.glActiveTexture(GL_TEXTURE1);
            gl.glBindTexture(GL_TEXTURE_2D, mt ? mt->id : white_);
            gl.glUniform1f(uRange_, l.maskRange.at(now));
            gl.glUniform1f(uFuzz_, std::max(0.01f, l.maskFuzz));
            gl.glUniform1f(uFadeIn_, l.maskFadeIn ? 1.0f : 0.0f);
        } else if (l.shader == 3) {
            use(3);
            gl.glBlendFunc(GL_DST_COLOR, GL_ONE_MINUS_SRC_ALPHA);
        } else {
            use(0);
        }
        quad(t->id, pts, uv, 1, 1, 1, a);
        if (l.shader == 3) gl.glBlendFuncSeparate(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA, GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
    };
    std::string tex = l.tex;
    if (l.lipChar >= 0 && !l.lipPrefix.empty()) {
        // 07th-Mod lip-sync: pick the mouth frame from the loudness of this character's voice.
        int frame = 0;
        for (int s = kVoiceBase; s < kVoiceBase + kVoiceCount; s++) {
            if (g.voiceChar[s] != l.lipChar) continue;
            float v = g.audioBackend().level(s);
            if (v > 0.35f) frame = 2;
            else if (v > 0.12f) frame = std::max(frame, 1);
        }
        tex = l.lipPrefix + std::to_string(frame);
    }
    if (!l.prevTex.empty()) draw(l.prevTex, alpha * (1 - fade));
    draw(tex, alpha * fade);
}

void Renderer::drawScene(Game& g) {
    int w = sceneW_, h = sceneH_;
    ensureFbo(scene_, w, h);
    ensureFbo(old_, w, h);
    if (g.scene.transition.serial != lastSerial_) {
        std::swap(scene_, old_); // the last finished frame becomes the transition's starting picture
        lastSerial_ = g.scene.transition.serial;
    }
    placeholderLabels_.clear();
    bindTarget(scene_.fb, w, h);
    gl.glClearColor(0, 0, 0, 1);
    gl.glClear(GL_COLOR_BUFFER_BIT);
    gl.glBlendFuncSeparate(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA, GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
    float sx, sy;
    g.scene.shakeOffset(g.now(), sx, sy);
    drawLayer(g, g.scene.bg, true, sx, sy);
    std::vector<int> order;
    for (int i = 0; i < kLayerCount; i++) if (g.scene.layers[i].active) order.push_back(i);
    // Lower priority numbers are drawn in front.
    std::stable_sort(order.begin(), order.end(), [&](int a, int b) {
        const Layer &la = g.scene.layers[a], &lb = g.scene.layers[b];
        return la.priority != lb.priority ? la.priority > lb.priority : a > b;
    });
    for (int i : order) drawLayer(g, g.scene.layers[i], false, sx, sy);
    if (g.scene.face.active) drawLayer(g, g.scene.face, false, 0, 0);

    // Composite into the window.
    bindTarget(0, winW_, winH_);
    gl.glClearColor(0, 0, 0, 1);
    gl.glClear(GL_COLOR_BUFFER_BIT);
    gl.glDisable(GL_BLEND);
    use(2);
    const Transition& tr = g.scene.transition;
    bool trans = tr.active && tr.progress.running(g.now());
    Texture* mt = trans && !tr.mask.empty() ? image(g, tr.mask) : nullptr;
    gl.glActiveTexture(GL_TEXTURE2);
    gl.glBindTexture(GL_TEXTURE_2D, old_.tex);
    gl.glActiveTexture(GL_TEXTURE1);
    gl.glBindTexture(GL_TEXTURE_2D, mt ? mt->id : white_);
    gl.glUniform1f(uUseMask_, mt && !mt->placeholder ? 1.0f : 0.0f);
    gl.glUniform1f(uRange_, trans ? tr.progress.at(g.now()) : 1.0f);
    gl.glUniform1f(uFuzz_, std::max(0.01f, tr.fuzz));
    const Film& f = g.scene.film;
    gl.glUniform1f(uFilmType_, f.active ? (float)f.type : -1.0f);
    gl.glUniform1f(uFilmPower_, f.active ? f.power.at(g.now()) : 0.0f);
    float fr = f.r / 255.0f, fg = f.g / 255.0f, fb = f.b / 255.0f;
    if (f.r == 0 && f.g == 0 && f.b == 0) fr = fg = fb = 1;
    gl.glUniform3f(uFilmColor_, fr, fg, fb);
    float pts[8] = {gameX_, gameY_, gameX_ + gameW_, gameY_, gameX_ + gameW_, gameY_ + gameH_, gameX_, gameY_ + gameH_};
    static const float uvFlip[8] = {0, 1, 1, 1, 1, 0, 0, 0}; // FBO textures are stored bottom-up
    quad(scene_.tex, pts, uvFlip, 1, 1, 1, 1);
    gl.glEnable(GL_BLEND);
    gl.glBlendFuncSeparate(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA, GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
    use(0);
    // Name tags on stand-ins for images the game folder doesn't have.
    if (font.ok())
        for (auto& [name, c] : placeholderLabels_) {
            float ux = c.first / sceneW_ * uiW_, uy = c.second / sceneH_ * 720;
            rect(ux - 210, uy - 22, 420, 44, 0x000000A0);
            label("missing: " + name, ux - 205, uy - 22, 410, 44, 20, 0xFFD080FF);
        }
}

// ---------------------------------------------------------------- message window and UI

void Renderer::rect(float x, float y, float w, float h, uint32_t rgba) {
    float pts[8] = {px(x), py(y), px(x + w), py(y), px(x + w), py(y + h), px(x), py(y + h)};
    static const float uv[8] = {0, 0, 1, 0, 1, 1, 0, 1};
    use(0);
    quad(white_, pts, uv, (rgba >> 24) / 255.0f, ((rgba >> 16) & 255) / 255.0f, ((rgba >> 8) & 255) / 255.0f,
         (rgba & 255) / 255.0f);
}

void Renderer::border(float x, float y, float w, float h, float t, uint32_t rgba) {
    rect(x, y, w, t, rgba);
    rect(x, y + h - t, w, t, rgba);
    rect(x, y, t, h, rgba);
    rect(x + w - t, y, t, h, rgba);
}

TextLayout Renderer::layoutText(const std::string& s, float maxW, float sizeUi, uint32_t rgba, float lineSpacingUi,
                                float linePitch) {
    return font.layout(s, maxW * uiScale_, std::max(6, (int)std::lround(sizeUi * uiScale_)),
                       (int)std::lround(lineSpacingUi * uiScale_), rgba, linePitch);
}

void Renderer::drawText(const TextLayout& l, float x, float y, int visible, float alpha, bool shadow,
                        float scroll) {
    use(0);
    static const float uv[8] = {0, 0, 1, 0, 1, 1, 0, 1};
    int n = visible < 0 ? (int)l.glyphs.size() : std::min(visible, (int)l.glyphs.size());
    float ox = px(x), oy = py(y);
    float sh = std::max(1.0f, std::round(uiScale_ * 1.5f));
    for (int pass = shadow ? 0 : 1; pass < 2; pass++) {
        for (int i = 0; i < n; i++) {
            const PlacedGlyph& pg = l.glyphs[i];
            if (scroll > 0 && pg.y < l.glyphs[0].y + scroll) continue;
            const Glyph& gl0 = font.glyph(pg.cp, pg.size);
            if (!gl0.tex) continue;
            float gx = std::round(ox + pg.x), gy = std::round(oy + pg.y - scroll);
            if (pass == 0) { gx += sh; gy += sh; }
            float pts[8] = {gx, gy, gx + gl0.w, gy, gx + gl0.w, gy + gl0.h, gx, gy + gl0.h};
            float r = (pg.rgba >> 24) / 255.0f, g = ((pg.rgba >> 16) & 255) / 255.0f, b = ((pg.rgba >> 8) & 255) / 255.0f;
            float a = (pg.rgba & 255) / 255.0f * alpha;
            if (pass == 0) quad(gl0.tex, pts, uv, 0, 0, 0, a * 0.8f);
            else quad(gl0.tex, pts, uv, r, g, b, a);
        }
    }
}

void Renderer::label(const std::string& s, float x, float y, float w, float h, float sizeUi, uint32_t rgba) {
    TextLayout l = layoutText(s, w, sizeUi, rgba);
    float lw = l.width / uiScale_, lh = l.height / uiScale_;
    drawText(l, x + (w - lw) / 2, y + (h - lh) / 2);
}

void Renderer::drawMessageWindow(Game& g) {
    float a = g.scene.windowAlpha.at(g.now());
    bool english = g.english();
    const std::string& text = english ? g.text.en : g.text.jp;
    if (a <= 0.01f || text.empty()) return;
    const WindowLayout& L = g.windowLayout();
    float k = 720.0f / 768.0f;
    float widen = uiW_ / baseUiW_; // the layouts are for the game's own aspect; use the whole screen
    float w = std::min(std::min(L.w * k, baseUiW_ - 20) * widen, uiW_ - 20), h = std::min(L.h * k, 700.0f);
    float cx = uiW_ / 2 + (L.x + g.guiOffset()) * k * widen, cy = 360 - L.y * k;
    float top = std::clamp(cy - h / 2, 10.0f, 710 - h);
    float left = std::clamp(cx - w / 2, 10.0f, uiW_ - 10 - w);

    // Window background: the game's own filter image when present, else a dark panel.
    float opacity = std::clamp(g.flags.getGlobal("GWindowOpacity"), 0, 100) / 100.0f;
    Texture* filter = image(g, g.advMode() ? "windo_filter_adv" : "windo_filter");
    if (filter && !filter->placeholder) {
        use(0);
        float pts[8] = {gameX_, gameY_, gameX_ + gameW_, gameY_, gameX_ + gameW_, gameY_ + gameH_, gameX_, gameY_ + gameH_};
        static const float uv[8] = {0, 0, 1, 0, 1, 1, 0, 1};
        quad(filter->id, pts, uv, 1, 1, 1, a * opacity);
    } else {
        rect(left, top, w, h, (uint32_t)(0x00000000 | (uint32_t)(a * opacity * 255 * 0.9f)));
    }

    float tx = left + L.marginL * k, ty = top + L.marginT * k;
    float tw = w - (L.marginL + L.marginR) * k;
    float th = h - (L.marginT + L.marginB) * k; // room for text
    std::string key = text + "|" + std::to_string((int)tw) + "|" + std::to_string((int)th) + "|" +
                      std::to_string(L.fontSize) + "|" + std::to_string(L.lineSpacing) + "|" +
                      std::to_string((int)std::lround(uiScale_ * 1000));
    if (key != windowCacheKey_) {
        // Long pages: first tighten the line spacing, then shrink the font until the text fits.
        const float pitch = 1.15f;
        windowLayout_ = layoutText(text, tw, L.fontSize * k, 0xFFFFFFFF, L.lineSpacing * k, pitch);
        for (float s = 1.0f; windowLayout_.height > th * uiScale_ && s > 0.69f; s -= 0.05f)
            windowLayout_ = layoutText(text, tw, L.fontSize * k * s, 0xFFFFFFFF, 1, pitch);
        windowCacheKey_ = key;
    }
    int visible = g.text.visibleChars(english, g.now());
    // Still too tall: scroll by whole lines so the newest visible line stays in the box.
    float scroll = 0;
    if (visible > 0 && windowLayout_.height > th * uiScale_ && !windowLayout_.glyphs.empty()) {
        const auto& gs = windowLayout_.glyphs;
        float first = gs.front().y;
        float need = gs[std::min(visible, (int)gs.size()) - 1].y - first + windowLayout_.lineHeight - th * uiScale_;
        if (need > 0)
            for (const PlacedGlyph& pg : gs)
                if (pg.y - first >= need) { scroll = pg.y - first; break; }
    }
    drawText(windowLayout_, tx, ty, visible, a, true, scroll);
    // Blinking "tap to continue" mark after the last character.
    if (g.waitingForClick() && !g.text.typing(g.now()) && fmod(g.now(), 1000) < 600 && !windowLayout_.glyphs.empty()) {
        const PlacedGlyph& last = windowLayout_.glyphs.back();
        const Glyph& lg = font.glyph(last.cp, last.size);
        TextLayout mark = layoutText("\xE2\x96\xBC", 100, L.fontSize * k * 0.6f, 0xFFFFFFFF);
        drawText(mark, tx + (last.x + lg.advance) / uiScale_ + 4, ty + (last.y - scroll) / uiScale_ + 4, -1, a);
    }
}

bool Renderer::screenshot(const std::string& path) {
    std::vector<uint8_t> px((size_t)winW_ * winH_ * 4);
    gl.glBindFramebuffer(GL_FRAMEBUFFER, 0);
    gl.glPixelStorei(GL_PACK_ALIGNMENT, 4);
    gl.glReadPixels(0, 0, winW_, winH_, GL_RGBA, GL_UNSIGNED_BYTE, px.data());
    SDL_Surface* s = SDL_CreateRGBSurfaceWithFormat(0, winW_, winH_, 32, SDL_PIXELFORMAT_ABGR8888);
    if (!s) return false;
    for (int y = 0; y < winH_; y++)
        memcpy((uint8_t*)s->pixels + (size_t)y * s->pitch, &px[(size_t)(winH_ - 1 - y) * winW_ * 4], (size_t)winW_ * 4);
    bool ok = IMG_SavePNG(s, path.c_str()) == 0;
    SDL_FreeSurface(s);
    return ok;
}

} // namespace mg
