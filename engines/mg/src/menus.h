// VN Player's own menus, standing in for the Unity UI of the original game: title, chapter
// preview, chapter screen, tips, choices, language prompt, and a system menu (Back / ☰).
#pragma once
#include <functional>
#include <string>
#include <vector>

#include "game.h"
#include "renderer.h"

namespace mg {

class Menus {
public:
    void draw(Renderer& r, Game& g);
    bool tap(Game& g, float ux, float uy); // true if a menu used the tap
    void back(Game& g);                    // Back key / Escape / ☰
    // While a menu of ours is open the game is paused (its own screens wait for an answer anyway).
    bool gamePaused() const { return sys_ != Sys::None; }
    bool active(Game& g) const { return sys_ != Sys::None || g.waitState() == Wait::Ui; }
    bool quitRequested = false;

private:
    enum class Sys { None, Main, History, Save, Load };
    struct Button {
        float x, y, w, h;
        std::string label;
        std::function<void()> action;
        bool highlight = false;
    };
    void button(float x, float y, float w, float h, const std::string& label, std::function<void()> action,
                bool highlight = false);
    void column(Renderer& r, float cx, float top, float w, float h, float gap,
                const std::vector<std::pair<std::string, std::function<void()>>>& items);
    void drawButtons(Renderer& r);
    void drawGameScreen(Renderer& r, Game& g);
    void drawSystemMenu(Renderer& r, Game& g);
    void drawHistory(Renderer& r, Game& g);
    void drawSlots(Renderer& r, Game& g, bool saving);
    std::vector<int> visibleTips(Game& g, int mode);

    std::vector<Button> buttons_;
    struct QueuedText { TextLayout layout; float x, y; };
    std::vector<QueuedText> textQueue_;
    Sys sys_ = Sys::None;
    int tipsPage_ = 0;
    int historyOffset_ = 0;
    int slotPage_ = 0;
    std::string notice_;
    double noticeUntil_ = 0;
};

} // namespace mg
