// The game: script interpreter + scene/text/audio state + UI requests.
//
// Time is engine milliseconds (`now`). Each frame the host calls update(dt); the script runs
// until something blocks (a wait, text waiting for a tap, an animation with block=TRUE, or a
// screen like the title menu that the UI must answer with uiDone()).
#pragma once
#include <functional>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <vector>

#include "assets.h"
#include "audio.h"
#include "json.h"
#include "memory.h"
#include "scene.h"
#include "script.h"
#include "text.h"

namespace mg {

struct Value {
    enum Type { Null, Int, Str } type = Null;
    int i = 0;
    std::string s;
    static Value of(int v) { Value x; x.type = Int; x.i = v; return x; }
    static Value of(std::string v) { Value x; x.type = Str; x.s = std::move(v); return x; }
    int asInt() const;
    std::string asStr() const { return type == Str ? s : type == Int ? std::to_string(i) : std::string(); }
};

struct UiRequest {
    enum Kind { None, Title, ChapterPreview, ChapterScreen, Tips, Extras, Select, LanguagePrompt } kind = None;
    int arg = 0;                      // Tips: 0 all (local), 1 new, 2 all (global)
    std::vector<std::string> choices; // Select
};

struct Tip {
    int id = 0;
    std::string script, title, titleJp;
    int unlockChapter = 0;
};

// Message window geometry from ModADV/NVLModeSettingLoad (07th-Mod), in UI units.
struct WindowLayout {
    std::string nameFormat = "{0}";
    int x = 0, y = -10, w = 1240, h = 720; // vanilla defaults; 07th-Mod sets its own
    int marginL = 60, marginT = 30, marginR = 50, marginB = 30;
    int fontId = 0, charSpacing = 0, lineSpacing = 8, fontSize = 34;
};

struct Frame {
    std::string file;
    int pc = 0;
};

struct SaveInfo {
    std::string slot;        // "01".."30", "quick"
    std::string description; // chapter / first words of the page
    long long time = 0;      // unix seconds
    bool exists = false;
};

enum class Wait { None, Time, Click, Typing, Actions, Ui, Slot, Ended };

class Game {
public:
    Game(const std::string& streamingAssets, const std::string& saveDir, std::unique_ptr<AudioBackend> audio);

    // Loads scripts (StreamingAssets/Update/*.txt), tips.json and global settings, then starts
    // the "init" script (or "flow" for releases without one). Returns false with `error` set.
    bool start(std::string& error);

    void update(double dtMs);
    void click();                      // tap / Enter
    void setSkipping(bool on) { skipping_ = on; }
    bool skipping() const { return skipping_; }
    void setAuto(bool on) { auto_ = on; autoAt_ = -1; }
    bool autoMode() const { return auto_; }

    const UiRequest& ui() const { return ui_; }
    void uiDone(int result);           // answer the current UiRequest (see game.cpp for meanings)
    void quit() { wait_ = Wait::Ended; }
    bool ended() const { return wait_ == Wait::Ended; }

    Wait waitState() const { return wait_; }
    bool waitingForClick() const { return wait_ == Wait::Click; }
    bool english() { return flags.getGlobal("GLanguage") != 0; }
    bool advMode() { return flags.getGlobal("GADVMode") == 1; }
    int messageSpeed();
    const WindowLayout& windowLayout() { return advMode() ? adv_ : nvl_; }
    double now() const { return now_; }
    float screenWidth() const { return 480.0f / aspect_; } // script units; height is 480
    float guiOffset() const { return guiX_; }

    // State shared with the renderer, UI and save system.
    Scene scene;
    TextBox text;
    Flags flags;
    Variables vars;
    Assets assets;
    std::vector<Tip> tips;
    SlotState slots[kSlotCount];
    int voiceChar[kSlotCount];          // lip-sync: character id per voice slot (-1 none)
    std::string saveDir;
    std::string savePointJp, savePointEn;
    bool inputEnabled = true, savingEnabled = true, skipEnabled = true, interfaceEnabled = true;
    bool trackAssets = false;           // tests: look up every image/audio name the scripts use

    // Diagnostics (tests and the error log).
    std::set<std::string> unknownCommands;
    std::vector<std::string> errors;
    long long instructionsRun = 0;
    int snapshotsTaken = 0;
    std::function<void(const std::string& line)> onTextLine; // tests: every OutputLine (current language)

    AudioBackend& audioBackend() { return *audio_; }
    void saveGlobals();

    // Saves (save.cpp). A snapshot is taken whenever a new page of text starts; saving writes
    // the latest snapshot, loading resumes at that page.
    bool canSave() const { return savingEnabled && !snapshot_.isNull(); }
    bool save(const std::string& slot);
    bool load(const std::string& slot);
    SaveInfo saveInfo(const std::string& slot);
    void takeSnapshot();

    // --- used by the command handlers (commands.cpp) ---
    Value eval(const Expr& e);
    int evalInt(const Expr& e) { return eval(e).asInt(); }
    std::string evalStr(const Expr& e);
    double dur(double ms) const { return skipping_ ? 0 : ms; }
    void waitTime(double ms);
    void waitActions() { if (scene.busy(now_)) wait_ = Wait::Actions; }
    void waitText(int mode);
    void waitUi(UiRequest req);
    void waitSlot(int slot) { waitSlot_ = slot; wait_ = Wait::Slot; }
    void callScript(const std::string& file, const std::string& block);
    void jumpScript(const std::string& file, const std::string& block);
    Frame& current() { return cur_; }
    void repeatCurrentInstruction() { cur_.pc--; }
    void error(const std::string& msg);
    void touchImage(const std::string& name);
    void playAudio(int slot, const std::string& folders, const std::string& name, int volume, bool loop,
                   double fadeInMs);
    float slotVolume(int slot, int scriptVolume);
    std::string bgmFolders();
    std::string seFolders();

    WindowLayout adv_, nvl_, nvlInAdv_;
    std::vector<std::string> bgmSets, seSets;
    float aspect_ = 0.75f; // height / width; 07th-Mod sets 0.5625 (16:9)
    float guiX_ = 0;
    int speedOverride = -1;

private:
    void runScript();
    void step();
    void ret();
    void execCall(const Expr& call, Value* result);
    void loadTips(const std::string& path);
    void loadGlobals();
    bool resolveWait();

    std::unique_ptr<AudioBackend> audio_;
    std::map<std::string, ScriptFile> scripts_;
    std::vector<Frame> stack_;
    Frame cur_;
    double now_ = 0;
    Wait wait_ = Wait::None;
    double waitUntil_ = 0;
    int waitSlot_ = -1;
    UiRequest ui_;
    bool skipping_ = false;
    bool auto_ = false;
    double autoAt_ = -1;
    std::set<std::string> warnedUnknown_;
    Json snapshot_;
};

// Command table (commands.cpp).
using Handler = Value (*)(Game&, const std::vector<Expr>&);
const std::map<std::string, Handler>& commandTable();

} // namespace mg
