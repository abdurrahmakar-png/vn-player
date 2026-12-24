// Text rendering: SDL_ttf glyphs cached as GL textures, and rich-text layout with wrapping.
#pragma once
#include <SDL_ttf.h>

#include <cstdint>
#include <map>
#include <string>
#include <vector>

#include "gl.h"

namespace mg {

struct Glyph {
    GLuint tex = 0;
    int w = 0, h = 0;      // bitmap size
    int advance = 0;
    int offsetY = 0;       // bitmap top relative to the line top
};

struct PlacedGlyph {
    uint32_t cp;
    float x, y;            // top-left of the line cell, pixels relative to the layout origin
    int size;
    uint32_t rgba;         // 0xRRGGBBAA
};

struct TextLayout {
    std::vector<PlacedGlyph> glyphs; // one per visible character (newlines excluded)
    float width = 0, height = 0;
    int lineHeight = 0;
};

class Font {
public:
    bool open(GL* gl, const std::string& path, std::string& err);
    void close();
    // Lays out rich text (<color=#rrggbb>, <size=+n>/<size=n>, \n) in a box `maxWidth` wide.
    // linePitch > 0 sets the line height to linePitch * font size instead of the font's own line
    // skip, which is very tall (about 1.45) in CJK fonts.
    TextLayout layout(const std::string& text, float maxWidth, int size, int lineSpacing, uint32_t rgba,
                      float linePitch = 0);
    const Glyph& glyph(uint32_t cp, int size);
    int lineHeight(int size);
    bool ok() const { return !path_.empty(); }

private:
    TTF_Font* at(int size);
    GL* gl_ = nullptr;
    std::string path_;
    std::map<int, TTF_Font*> fonts_;
    std::map<uint64_t, Glyph> glyphs_;
};

uint32_t decodeUtf8(const std::string& s, size_t& i);

} // namespace mg
