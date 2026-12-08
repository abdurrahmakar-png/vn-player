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
#include "mgwrite.h"

#include <dirent.h>
#include <fstream>
#include <sstream>

int main(int argc, char** argv) {
    if (argc < 2) { std::fprintf(stderr, "usage: %s <StreamingAssets> [--print-lines]\n", argv[0]); return 2; }
    bool printLines = false, compiled = false;
    double maxGameMinutes = 24 * 60;
    for (int i = 2; i < argc; i++) {
        if (!std::strcmp(argv[i], "--print-lines")) printLines = true;
        if (!std::strcmp(argv[i], "--compiled")) compiled = true;
        if (!std::strcmp(argv[i], "--max-minutes") && i + 1 < argc) maxGameMinutes = std::atof(argv[++i]);
    }
    std::string saveDir = "/tmp/mg_headless_save";
    (void)!std::system(("rm -rf " + saveDir).c_str());

    std::string root = argv[1];
    if (compiled) {
        // Build a Steam-style StreamingAssets: CompiledScripts/*.mg only, no Update/ text.
        std::string tmp = "/tmp/mg_headless_compiled";
        (void)!std::system(("rm -rf " + tmp + " && mkdir -p " + tmp + "/CompiledScripts").c_str());
        (void)!std::system(("cp " + root + "/tips.json " + tmp + "/ 2>/dev/null").c_str());
        int n = 0;
        if (DIR* d = opendir((root + "/Update").c_str())) {
            while (dirent* e = readdir(d)) {
                std::string f = e->d_name;
                if (f.size() < 5 || f.substr(f.size() - 4) != ".txt") continue;
                std::ifstream in(root + "/Update/" + f);
                std::stringstream ss;
                ss << in.rdbuf();
                std::string name = mg::lower(f.substr(0, f.size() - 4));
                std::ofstream(tmp + "/CompiledScripts/" + name + ".mg", std::ios::binary)
                    << mgtest::encode(mg::compileScript(name, ss.str()));
                n++;
            }
            closedir(d);
        }
        std::printf("compiled %d scripts to %s/CompiledScripts\n", n, tmp.c_str());
        root = tmp;
    }
    mg::Game g(root, saveDir, nullptr);
    g.trackAssets = true;
    long lines = 0;
    // Save round-trip: at the first new page after line 3000, save; record the next lines;
    // then load and check the same page and lines play again.
    enum { Before, Recording, Replaying, Done } saveTest = Before;
    int lastSnapshots = 0;
    std::vector<std::string> afterSave, afterLoad;
    std::string savedLine;
    bool saveOk = false;
    g.onTextLine = [&](const std::string& l) {
        lines++;
        if (printLines) std::printf("%s\n", l.c_str());
        bool newPage = g.snapshotsTaken != lastSnapshots;
        lastSnapshots = g.snapshotsTaken;
        if (saveTest == Before && lines >= 3000 && newPage && g.canSave()) {
            saveOk = g.save("01");
            savedLine = l;
            saveTest = Recording;
        } else if (saveTest == Recording && afterSave.size() < 40) {
            afterSave.push_back(l);
        } else if (saveTest == Replaying && afterLoad.size() < 41) {
            afterLoad.push_back(l);
        }
    };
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
        if (saveTest == Recording && afterSave.size() >= 40) {
            if (!g.load("01")) { std::printf("load failed\n"); return 1; }
            saveTest = Replaying;
        }
        if (saveTest == Replaying && afterLoad.size() >= 41) saveTest = Done;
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
    std::vector<std::string> expect{savedLine};
    expect.insert(expect.end(), afterSave.begin(), afterSave.end());
    bool saveRoundTrip = saveOk && saveTest == Done && afterLoad == expect;
    std::printf("save/load round trip: %s\n", saveRoundTrip ? "ok" : "FAILED");
    if (!saveRoundTrip && !afterLoad.empty())
        std::printf("  expected: %s\n  got:      %s\n", expect[0].c_str(), afterLoad[0].c_str());
    bool ok = cleared && finished && g.errors.empty() && g.unknownCommands.empty() && saveRoundTrip;
    std::printf("RESULT: %s\n", ok ? "PASS" : "FAIL");
    return ok ? 0 : 1;
}
