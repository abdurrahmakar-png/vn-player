// Plays a whole game without graphics or sound: taps through every line, answers every screen,
// reads every tip once, and checks the run reaches the end (GFlag_GameClear) without errors.
// Usage: mg_headless <StreamingAssets dir> [--max-minutes N] [--print-lines]
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <set>
#include <string>

#include "game.h"

int main(int argc, char** argv) {
    if (argc < 2) { std::fprintf(stderr, "usage: %s <StreamingAssets> [--print-lines]\n", argv[0]); return 2; }
    bool printLines = false;
    double maxGameMinutes = 24 * 60;
    for (int i = 2; i < argc; i++) {
        if (!std::strcmp(argv[i], "--print-lines")) printLines = true;
        if (!std::strcmp(argv[i], "--max-minutes") && i + 1 < argc) maxGameMinutes = std::atof(argv[++i]);
    }
    std::string saveDir = "/tmp/mg_headless_save";
    (void)!std::system(("rm -rf " + saveDir).c_str());

    mg::Game g(argv[1], saveDir, nullptr);
    g.trackAssets = true;
    long lines = 0;
    g.onTextLine = [&](const std::string& l) { lines++; if (printLines) std::printf("%s\n", l.c_str()); };
    std::string err;
    if (!g.start(err)) { std::fprintf(stderr, "start failed: %s\n", err.c_str()); return 1; }

    auto t0 = std::chrono::steady_clock::now();
    std::map<int, int> screens;
    std::set<int> readTips;
    std::set<int> chapterScreensWithTips;
    bool cleared = false, finished = false;
    long iterations = 0;
    while (!g.ended() && g.now() < maxGameMinutes * 60000) {
        iterations++;
        g.update(50);
        if (g.waitingForClick()) g.click();
        if (g.waitState() != mg::Wait::Ui) continue;
        const mg::UiRequest& ui = g.ui();
        screens[ui.kind]++;
        int day = g.flags.getLocal("LOnikakushiDay");
        switch (ui.kind) {
        case mg::UiRequest::Title:
            if (g.flags.getGlobal("GFlag_GameClear") == 1) { cleared = true; finished = true; g.uiDone(-1); }
            else g.uiDone(0);
            break;
        case mg::UiRequest::ChapterPreview: g.uiDone(1); break;
        case mg::UiRequest::ChapterScreen:
            // Visit the tips list once per chapter, then continue.
            if (chapterScreensWithTips.insert(day).second) g.uiDone(1);
            else g.uiDone(0);
            break;
        case mg::UiRequest::Tips: {
            int pick = -1;
            for (size_t k = 0; k < g.tips.size(); k++)
                if (g.tips[k].unlockChapter <= day && !readTips.count((int)k)) { pick = (int)k; break; }
            if (pick >= 0) readTips.insert(pick);
            g.uiDone(pick);
            break;
        }
        case mg::UiRequest::Select: g.uiDone(0); break;
        case mg::UiRequest::LanguagePrompt: g.uiDone(1); break;
        default: g.uiDone(-1); break;
        }
    }
    double secs = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();

    std::printf("\n=== headless run ===\n");
    std::printf("reached ending: %s\n", cleared ? "yes" : "NO");
    std::printf("game time: %.1f min, wall time: %.2f s, instructions: %lld, lines: %ld\n", g.now() / 60000,
                secs, g.instructionsRun, lines);
    std::printf("screens: title %d, preview %d, chapter %d, tips %d, select %d, language %d\n",
                screens[mg::UiRequest::Title], screens[mg::UiRequest::ChapterPreview],
                screens[mg::UiRequest::ChapterScreen], screens[mg::UiRequest::Tips],
                screens[mg::UiRequest::Select], screens[mg::UiRequest::LanguagePrompt]);
    std::printf("tips read: %zu of %zu\n", readTips.size(), g.tips.size());
    std::printf("unknown commands (%zu):", g.unknownCommands.size());
    for (auto& c : g.unknownCommands) std::printf(" %s", c.c_str());
    std::printf("\nscript errors (%zu):\n", g.errors.size());
    for (size_t i = 0; i < g.errors.size() && i < 20; i++) std::printf("  %s\n", g.errors[i].c_str());
    size_t img = 0, aud = 0;
    for (auto& m : g.assets.missing) (m.rfind("image:", 0) == 0 ? img : aud)++;
    std::printf("missing assets (expected without the game files): %zu images, %zu audio\n", img, aud);
    bool ok = cleared && finished && g.errors.empty() && g.unknownCommands.empty();
    std::printf("RESULT: %s\n", ok ? "PASS" : "FAIL");
    return ok ? 0 : 1;
}
