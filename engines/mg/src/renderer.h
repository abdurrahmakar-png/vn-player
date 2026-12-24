// OpenGL ES 2 renderer for the scene state, the message window and the UI.
//
// Frame: the scene (background + layers) is drawn into an offscreen buffer at the game's
// resolution. When a scene transition starts, the previous buffer becomes the "old" picture.
// The composite pass blends old -> new (plain or through a mask image), applies the film
// effect, and stretches the picture to fill the window. Text and menus are drawn on top in "UI
// units": 720 tall, width to match the window's aspect (so they are not stretched), origin top-left.
#pragma once
#include <list>
#include <map>
#include <vector>
#include <string>

#include "font.h"
#include "game.h"
#include "gl.h"

namespace mg {

struct Texture {
    GLuint id = 0;
    int w = 0, h = 0;
    size_t bytes = 0;
    bool placeholder = false;
    unsigned lastFrame = 0;
};

class Renderer {
public:
    bool init(std::string& err);
    bool openFont(const std::string& path, std::string& err) { return font.open(&gl, path, err); }
    void shutdown();

    void resize(int windowW, int windowH, float gameAspectW); // gameAspectW = width/height (16/9)
    void beginFrame();
    void drawScene(Game& g);
    void drawMessageWindow(Game& g);
    bool screenshot(const std::string& pngPath);

    // ---- UI helpers (UI units) ----
    float uiW() const { return uiW_; }
    float uiH() const { return 720.0f; }
    void rect(float x, float y, float w, float h, uint32_t rgba);
    void border(float x, float y, float w, float h, float t, uint32_t rgba);
    TextLayout layoutText(const std::string& s, float maxW, float sizeUi, uint32_t rgba, float lineSpacingUi = 4,
                          float linePitch = 0);
    // Lines above `scroll` (layout pixels) are hidden and the rest move up by it.
    void drawText(const TextLayout& l, float x, float y, int visible = -1, float alpha = 1, bool shadow = true,
                  float scroll = 0);
    // Text centred in a box.
    void label(const std::string& s, float x, float y, float w, float h, float sizeUi, uint32_t rgba);
    bool windowToUi(float px, float py, float& ux, float& uy) const;
    float pixelsToUi(float p) const { return p / uiScale_; } // TextLayout sizes are in pixels

    Font font;
    GL gl;

private:
    struct Fbo { GLuint fb = 0, tex = 0; int w = 0, h = 0; };
    void ensureFbo(Fbo& f, int w, int h);
    Texture* image(Game& g, const std::string& name, const std::string& filter = "", int filterAlpha = 256);
    Texture* placeholder(const std::string& name, bool background);
    void drawLayer(Game& g, const Layer& l, bool isBg, float shakeX, float shakeY);
    void bindTarget(GLuint fb, int w, int h);
    // Draws a textured quad. pts: 4 corners (TL, TR, BR, BL) in target pixels.
    void quad(GLuint tex, const float* pts, const float* uv, float r, float g, float b, float a);
    void use(int mode);
    void evict();

    // UI units -> window pixels
    float px(float ux) const { return gameX_ + ux * uiScale_; }
    float py(float uy) const { return gameY_ + uy * uiScale_; }

    GLuint prog_ = 0, vbo_ = 0, white_ = 0;
    GLint uTex_ = -1, uMask_ = -1, uOld_ = -1, uColor_ = -1, uMode_ = -1, uRange_ = -1, uFuzz_ = -1,
          uFadeIn_ = -1, uUseMask_ = -1, uFilmType_ = -1, uFilmPower_ = -1, uFilmColor_ = -1;
    int targetW_ = 1, targetH_ = 1;
    int winW_ = 1, winH_ = 1;
    float gameX_ = 0, gameY_ = 0, gameW_ = 1, gameH_ = 1, uiW_ = 1280, uiScale_ = 1;
    int sceneW_ = 1, sceneH_ = 1; // offscreen scene size: the game's own aspect, stretched on screen
    float baseUiW_ = 1280;        // uiW_ the game's window layouts were made for (its own aspect)
    Fbo scene_, old_;
    int lastSerial_ = 0;
    unsigned frame_ = 0;
    std::map<std::string, Texture> textures_;
    size_t textureBytes_ = 0;
    std::string windowCacheKey_;
    // Missing images drawn this frame: name and centre in game-area pixels (labelled on top).
    std::vector<std::pair<std::string, std::pair<float, float>>> placeholderLabels_;
    TextLayout windowLayout_;
    // Masked layer drawing state set by drawLayer before quad().
    GLuint maskTex_ = 0;
    float maskRange_ = 0, maskFuzz_ = 0.45f;
    bool maskFadeIn_ = true;
};

} // namespace mg
