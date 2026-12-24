#include "font.h"

#include <cmath>
#include <cstdlib>

#include "util.h"

namespace mg {

uint32_t decodeUtf8(const std::string& s, size_t& i) {
    unsigned char c = (unsigned char)s[i++];
    if (c < 0x80) return c;
    int extra = c >= 0xF0 ? 3 : c >= 0xE0 ? 2 : c >= 0xC0 ? 1 : 0;
    uint32_t cp = c & (0x3F >> extra);
    for (int k = 0; k < extra && i < s.size(); k++) cp = (cp << 6) | ((unsigned char)s[i++] & 0x3F);
    return cp;
}

bool Font::open(GL* gl, const std::string& path, std::string& err) {
    gl_ = gl;
    if (!TTF_WasInit() && TTF_Init() != 0) { err = TTF_GetError(); return false; }
    TTF_Font* f = TTF_OpenFont(path.c_str(), 32);
    if (!f) { err = "cannot open font " + path + ": " + TTF_GetError(); return false; }
    fonts_[32] = f;
    path_ = path;
    return true;
}

void Font::close() {
    for (auto& [k, g] : glyphs_) if (g.tex) gl_->glDeleteTextures(1, &g.tex);
    glyphs_.clear();
    for (auto& [k, f] : fonts_) TTF_CloseFont(f);
    fonts_.clear();
}

TTF_Font* Font::at(int size) {
    size = std::clamp(size, 6, 200);
    auto it = fonts_.find(size);
    if (it != fonts_.end()) return it->second;
    TTF_Font* f = TTF_OpenFont(path_.c_str(), size);
    if (!f) f = fonts_.begin()->second;
    fonts_[size] = f;
    return f;
}

int Font::lineHeight(int size) { return TTF_FontLineSkip(at(size)); }

const Glyph& Font::glyph(uint32_t cp, int size) {
    uint64_t key = ((uint64_t)size << 32) | cp;
    auto it = glyphs_.find(key);
    if (it != glyphs_.end()) return it->second;
    Glyph g;
    TTF_Font* f = at(size);
    int minx, maxx, miny, maxy, adv;
    if (TTF_GlyphMetrics32(f, cp, &minx, &maxx, &miny, &maxy, &adv) == 0) g.advance = adv;
    if (cp != ' ' && cp != 0x3000) {
        SDL_Color white{255, 255, 255, 255};
        if (SDL_Surface* s = TTF_RenderGlyph32_Blended(f, cp, white)) {
            SDL_Surface* rgba = SDL_ConvertSurfaceFormat(s, SDL_PIXELFORMAT_ABGR8888, 0);
            SDL_FreeSurface(s);
            if (rgba) {
                gl_->glGenTextures(1, &g.tex);
                gl_->glBindTexture(GL_TEXTURE_2D, g.tex);
                gl_->glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
                gl_->glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
                gl_->glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
                gl_->glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
                gl_->glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
                SDL_LockSurface(rgba);
                // Rows must be tightly packed for glTexImage2D.
                std::vector<uint8_t> px((size_t)rgba->w * rgba->h * 4);
                for (int y = 0; y < rgba->h; y++)
                    memcpy(&px[(size_t)y * rgba->w * 4], (uint8_t*)rgba->pixels + (size_t)y * rgba->pitch,
                           (size_t)rgba->w * 4);
                SDL_UnlockSurface(rgba);
                gl_->glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, rgba->w, rgba->h, 0, GL_RGBA, GL_UNSIGNED_BYTE, px.data());
                g.w = rgba->w;
                g.h = rgba->h;
                SDL_FreeSurface(rgba);
            }
        }
    }
    if (cp == 0x3000) g.advance = std::max(g.advance, size);
    return glyphs_[key] = g;
}

static bool isCjk(uint32_t cp) {
    return (cp >= 0x2E80 && cp <= 0x9FFF) || (cp >= 0xF900 && cp <= 0xFAFF) || (cp >= 0xFF00 && cp <= 0xFFEF) ||
           (cp >= 0x3000 && cp <= 0x303F);
}

// Characters that must not start a line in Japanese text.
static bool noLineStart(uint32_t cp) {
    switch (cp) {
    case 0x3001: case 0x3002: case 0xFF0C: case 0xFF0E: case 0x300D: case 0x300F: case 0xFF09:
    case 0x2026: case 0x30FC: case 0xFF01: case 0xFF1F: case 0x3063: case 0x30C3: case 0x3041:
    case 0x3043: case 0x3045: case 0x3047: case 0x3049: case 0x3083: case 0x3085: case 0x3087:
    case ',': case '.': case '!': case '?': case ')': case '"':
        return true;
    default: return false;
    }
}

TextLayout Font::layout(const std::string& text, float maxWidth, int baseSize, int lineSpacing, uint32_t rgba,
                        float linePitch) {
    TextLayout out;
    std::vector<uint32_t> colors{rgba};
    std::vector<int> sizes{baseSize};
    auto pitch = [&](int size) { return linePitch > 0 ? (int)std::lround(size * linePitch) : lineHeight(size); };
    int lineH = pitch(baseSize);
    float x = 0, y = 0;
    out.lineHeight = lineH;
    size_t lineStart = 0;        // index into out.glyphs of the current line's first glyph
    int lastBreak = -1;          // glyph index after the last space on this line (Latin wrapping)
    auto newline = [&]() {
        y += lineH + lineSpacing;
        x = 0;
        lineH = pitch(sizes.back()); // a larger name line must not stretch the lines after it
        lineStart = out.glyphs.size();
        lastBreak = -1;
    };
    for (size_t i = 0; i < text.size();) {
        if (text[i] == '<') {
            size_t e = text.find('>', i);
            if (e != std::string::npos) {
                std::string tag = lower(text.substr(i + 1, e - i - 1));
                if (tag.rfind("color=", 0) == 0) {
                    std::string v = tag.substr(6);
                    if (!v.empty() && v[0] == '"') v = v.substr(1, v.size() - 2);
                    if (!v.empty() && v[0] == '#') v = v.substr(1);
                    uint32_t c = (uint32_t)std::strtoul(v.c_str(), nullptr, 16);
                    if (v.size() == 6) c = (c << 8) | 0xFF;
                    else if (v.size() == 3) {
                        uint32_t r = (c >> 8) & 0xF, gg = (c >> 4) & 0xF, b = c & 0xF;
                        c = (r * 17 << 24) | (gg * 17 << 16) | (b * 17 << 8) | 0xFF;
                    }
                    colors.push_back(c);
                } else if (tag == "/color") {
                    if (colors.size() > 1) colors.pop_back();
                } else if (tag.rfind("size=", 0) == 0) {
                    std::string v = tag.substr(5);
                    int s = v[0] == '+' || v[0] == '-' ? sizes.back() + std::atoi(v.c_str()) * baseSize / 30
                                                       : std::atoi(v.c_str()) * baseSize / 30;
                    sizes.push_back(std::max(6, s));
                } else if (tag == "/size") {
                    if (sizes.size() > 1) sizes.pop_back();
                }
                // Unknown tags (<b>, <i>, ...) are dropped.
                i = e + 1;
                continue;
            }
        }
        uint32_t cp = decodeUtf8(text, i);
        if (cp == '\r') continue;
        if (cp == '\n') { newline(); continue; }
        int size = sizes.back();
        lineH = std::max(lineH, pitch(size));
        const Glyph& g = glyph(cp, size);
        if (x + g.advance > maxWidth && x > 0) {
            if (cp == ' ') { newline(); continue; }
            if (!isCjk(cp) && lastBreak > (int)lineStart && lastBreak < (int)out.glyphs.size()) {
                // Move the last word to the next line.
                float shift = out.glyphs[lastBreak].x;
                y += lineH + lineSpacing;
                for (size_t k = lastBreak; k < out.glyphs.size(); k++) {
                    out.glyphs[k].x -= shift;
                    out.glyphs[k].y = y;
                }
                x -= shift;
                lineH = pitch(size);
                lineStart = lastBreak;
                lastBreak = -1;
            } else if (!noLineStart(cp)) {
                newline();
            }
        }
        out.glyphs.push_back({cp, x, y, size, colors.back()});
        x += g.advance;
        out.width = std::max(out.width, x);
        if (cp == ' ' || isCjk(cp)) lastBreak = (int)out.glyphs.size();
    }
    out.height = y + lineH;
    return out;
}

} // namespace mg
