// Entry point (SDL_main on Android): window, GL context, frame loop and input.
//
// Arguments: --root <StreamingAssets dir> --save-dir <dir> [--font <ttf/ttc>] [--window WxH]
//            [--autotest <frames> --shots <dir>]   (desktop testing: auto-play and screenshots)
//
// Input: tap = next line / press a menu button; hold = skip while held; Back/Escape = menu.
#include <SDL.h>
#include <SDL_image.h>
#include <SDL_mixer.h>
#include <SDL_ttf.h>
#include <sys/stat.h>

#include <cstdlib>
#include <cstring>
#include <memory>
#include <string>

#include "audio_mixer.h"
#include "game.h"
#include "menus.h"
#include "renderer.h"
#include "util.h"

using namespace mg;

namespace {

struct Options {
    std::string root, saveDir, font;
    int winW = 1280, winH = 720;
    int autotest = 0;
    std::string shots;
};

Options parse(int argc, char** argv) {
    Options o;
    for (int i = 1; i < argc; i++) {
        std::string a = argv[i];
        auto next = [&]() -> std::string { return i + 1 < argc ? argv[++i] : ""; };
        if (a == "--root") o.root = next();
        else if (a == "--save-dir") o.saveDir = next();
        else if (a == "--font") o.font = next();
        else if (a == "--window") { std::string v = next(); std::sscanf(v.c_str(), "%dx%d", &o.winW, &o.winH); }
        else if (a == "--autotest") o.autotest = std::atoi(next().c_str());
        else if (a == "--shots") o.shots = next();
    }
    return o;
}

std::string defaultFont() {
    const char* candidates[] = {
        "/system/fonts/NotoSansCJK-Regular.ttc", "/system/fonts/NotoSansCJKjp-Regular.otf",
        "/system/fonts/DroidSansFallbackFull.ttf", "/system/fonts/DroidSansFallback.ttf",
        "/system/fonts/Roboto-Regular.ttf",
        "/usr/share/fonts/opentype/noto/NotoSansCJK-Regular.ttc",
        "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf",
    };
    for (const char* c : candidates) {
        struct stat st;
        if (stat(c, &st) == 0) return c;
    }
    return "";
}

// Shows a message until the user taps (start-up errors).
void showError(SDL_Window* win, Renderer& r, const std::string& msg) {
    MG_ERROR("%s", msg.c_str());
    for (bool done = false; !done;) {
        SDL_Event e;
        while (SDL_PollEvent(&e))
            if (e.type == SDL_QUIT || e.type == SDL_FINGERUP || e.type == SDL_MOUSEBUTTONUP || e.type == SDL_KEYUP) done = true;
        int w, h;
        SDL_GL_GetDrawableSize(win, &w, &h);
        r.resize(w, h, 16.0f / 9.0f);
        r.beginFrame();
        r.gl.glBindFramebuffer(GL_FRAMEBUFFER, 0);
        r.gl.glViewport(0, 0, w, h);
        r.gl.glClearColor(0.05f, 0.05f, 0.1f, 1);
        r.gl.glClear(GL_COLOR_BUFFER_BIT);
        if (r.font.ok()) {
            TextLayout l = r.layoutText("Higurashi engine could not start:\n\n" + msg + "\n\nTap to close.",
                                        r.uiW() - 120, 28, 0xFFFFFFFF);
            r.drawText(l, 60, 60);
        }
        SDL_GL_SwapWindow(win);
        SDL_Delay(30);
    }
}

} // namespace

int main(int argc, char** argv) {
    Options opt = parse(argc, argv);
    if (opt.font.empty()) opt.font = defaultFont();
    if (opt.saveDir.empty()) opt.saveDir = opt.root + "/../VNPlayerSaves";

    SDL_SetHint(SDL_HINT_ORIENTATIONS, "LandscapeLeft LandscapeRight");
    SDL_SetHint(SDL_HINT_TOUCH_MOUSE_EVENTS, "0"); // we handle fingers and mice separately
    SDL_SetHint(SDL_HINT_MOUSE_TOUCH_EVENTS, "0");
    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_AUDIO | SDL_INIT_EVENTS) != 0) {
        MG_ERROR("SDL_Init: %s", SDL_GetError());
        return 1;
    }
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_ES);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 2);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 0);
    SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1);
#ifdef __ANDROID__
    Uint32 flags = SDL_WINDOW_OPENGL | SDL_WINDOW_FULLSCREEN | SDL_WINDOW_ALLOW_HIGHDPI;
#else
    Uint32 flags = SDL_WINDOW_OPENGL | SDL_WINDOW_RESIZABLE | SDL_WINDOW_ALLOW_HIGHDPI;
#endif
    SDL_Window* win = SDL_CreateWindow("Higurashi", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, opt.winW,
                                       opt.winH, flags);
    if (!win) { MG_ERROR("SDL_CreateWindow: %s", SDL_GetError()); return 1; }
    SDL_GLContext ctx = SDL_GL_CreateContext(win);
    if (!ctx) { MG_ERROR("GL context: %s", SDL_GetError()); return 1; }
    SDL_GL_SetSwapInterval(1);
    IMG_Init(IMG_INIT_PNG);
    TTF_Init();
    if (Mix_OpenAudio(44100, MIX_DEFAULT_FORMAT, 2, 2048) != 0) MG_WARN("Audio unavailable: %s", Mix_GetError());
    Mix_Init(MIX_INIT_OGG);
    Mix_AllocateChannels(kSlotCount);

    Renderer r;
    std::string err;
    if (!r.init(err)) { MG_ERROR("Renderer: %s", err.c_str()); return 1; }
    if (opt.font.empty() || !r.openFont(opt.font, err)) MG_ERROR("Font: %s", err.c_str());

    auto audio = std::make_unique<MixerAudio>();
    MixerAudio* mixer = audio.get();
    auto game = std::make_unique<Game>(opt.root, opt.saveDir, std::move(audio));
    Game& g = *game;
    if (opt.root.empty() || !g.start(err)) {
        showError(win, r, opt.root.empty() ? std::string("No game folder given.") : err);
        return 1;
    }
    MG_INFO("Started: root=%s saves=%s font=%s", opt.root.c_str(), opt.saveDir.c_str(), opt.font.c_str());

    Menus menus;
    Uint32 last = SDL_GetTicks();
    bool pressed = false, held = false;
    Uint32 pressStart = 0;
    float pressX = 0, pressY = 0;
    int frame = 0, shot = 0;
    bool running = true;

    auto tapAt = [&](float wx, float wy) {
        float ux, uy;
        r.windowToUi(wx, wy, ux, uy);
        if (menus.tap(g, ux, uy)) return;
        g.setSkipping(false);
        g.click();
    };

    while (running) {
        SDL_Event e;
        int w, h;
        SDL_GL_GetDrawableSize(win, &w, &h);
        int ww, wh;
        SDL_GetWindowSize(win, &ww, &wh);
        float dpi = ww > 0 ? (float)w / ww : 1; // mouse coordinates are in window points
        while (SDL_PollEvent(&e)) {
            switch (e.type) {
            case SDL_QUIT: running = false; break;
            case SDL_APP_WILLENTERBACKGROUND: g.saveGlobals(); mixer->pauseAll(true); break;
            case SDL_APP_DIDENTERFOREGROUND: mixer->pauseAll(false); last = SDL_GetTicks(); break;
            case SDL_KEYDOWN:
                if (e.key.repeat) break;
                if (e.key.keysym.sym == SDLK_ESCAPE || e.key.keysym.sym == SDLK_AC_BACK) menus.back(g);
                else if (e.key.keysym.sym == SDLK_RETURN || e.key.keysym.sym == SDLK_SPACE) tapAt(-1, -1);
                else if (e.key.keysym.sym == SDLK_LCTRL || e.key.keysym.sym == SDLK_RCTRL) g.setSkipping(true);
                break;
            case SDL_KEYUP:
                if (e.key.keysym.sym == SDLK_LCTRL || e.key.keysym.sym == SDLK_RCTRL) g.setSkipping(false);
                break;
            case SDL_FINGERDOWN:
                if (pressed) break; // second finger: ignore
                pressed = true; held = false; pressStart = SDL_GetTicks();
                pressX = e.tfinger.x * w; pressY = e.tfinger.y * h;
                break;
            case SDL_FINGERUP:
                if (!pressed) break;
                pressed = false;
                if (held) { g.setSkipping(false); held = false; }
                else tapAt(e.tfinger.x * w, e.tfinger.y * h);
                break;
            case SDL_MOUSEBUTTONDOWN:
                if (e.button.which == SDL_TOUCH_MOUSEID) break;
                if (e.button.button == SDL_BUTTON_RIGHT) { menus.back(g); break; }
                pressed = true; held = false; pressStart = SDL_GetTicks();
                pressX = e.button.x * dpi; pressY = e.button.y * dpi;
                break;
            case SDL_MOUSEBUTTONUP:
                if (e.button.which == SDL_TOUCH_MOUSEID || e.button.button != SDL_BUTTON_LEFT || !pressed) break;
                pressed = false;
                if (held) { g.setSkipping(false); held = false; }
                else tapAt(e.button.x * dpi, e.button.y * dpi);
                break;
            }
        }
        // Holding a finger down on the game skips text until released.
        if (pressed && !held && !menus.active(g) && SDL_GetTicks() - pressStart > 700) {
            held = true;
            g.setSkipping(true);
        }

        Uint32 nowTicks = SDL_GetTicks();
        double dt = std::min<Uint32>(nowTicks - last, 100);
        last = nowTicks;

        if (opt.autotest > 0) {
            // Desktop test mode: advance quickly, answer screens, take screenshots.
            dt = 50;
            if (g.waitingForClick() && frame % 6 == 0) g.click();
            if (g.waitState() == Wait::Ui && frame % 10 == 0) {
                switch (g.ui().kind) {
                case UiRequest::Title: g.uiDone(g.flags.getGlobal("GFlag_GameClear") ? -1 : 0); break;
                case UiRequest::ChapterPreview: g.uiDone(1); break;
                case UiRequest::LanguagePrompt: g.uiDone(1); break;
                case UiRequest::Tips: g.uiDone(-1); break;
                default: g.uiDone(0); break;
                }
            }
        }

        if (opt.autotest > 0 && frame == opt.autotest / 2) menus.back(g);      // test: open the menu
        if (opt.autotest > 0 && frame == opt.autotest / 2 + 60) menus.back(g); // and close it
        if (!menus.gamePaused()) g.update(dt);
        if (g.ended() || menus.quitRequested) running = false;

        r.resize(w, h, g.screenWidth() / 480.0f);
        r.beginFrame();
        r.drawScene(g);
        r.drawMessageWindow(g);
        menus.draw(r, g);
        if (opt.autotest > 0 && !opt.shots.empty() && frame % 40 == 20) {
            char name[64];
            std::snprintf(name, sizeof name, "/shot_%03d.png", shot++);
            r.screenshot(opt.shots + name);
        }
        SDL_GL_SwapWindow(win);
        frame++;
        if (opt.autotest > 0 && frame >= opt.autotest) running = false;
    }

    g.saveGlobals();
    game.reset(); // stops sounds before the mixer closes
    r.shutdown();
    Mix_CloseAudio();
    SDL_GL_DeleteContext(ctx);
    SDL_DestroyWindow(win);
    SDL_Quit();
    return 0;
}
