// Unit tests for the script engine core (no game data needed).
#include <sys/stat.h>

#include <cstdio>
#include <fstream>
#include <functional>
#include <string>
#include <vector>

#include "game.h"
#include "mgwrite.h"

#include <dirent.h>
#include <sstream>
#include "text.h"

static int failures = 0, checks = 0;
#define CHECK(cond) do { checks++; if (!(cond)) { failures++; std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); } } while (0)
#define CHECK_EQ(a, b) do { checks++; auto _a = (a); auto _b = (b); if (!(_a == _b)) { failures++; \
    std::printf("FAIL %s:%d: %s == %s\n", __FILE__, __LINE__, #a, #b); } } while (0)

// Writes scripts into a temp StreamingAssets/Update folder and starts a game on them.
struct Fixture {
    std::string root;
    std::unique_ptr<mg::Game> g;
    std::vector<std::string> lines;
    explicit Fixture(const std::vector<std::pair<std::string, std::string>>& files) {
        static int n = 0;
        root = "/tmp/mg_unit_" + std::to_string(n++);
        (void)!std::system(("rm -rf " + root + " && mkdir -p " + root + "/Update").c_str());
        for (auto& [name, src] : files) std::ofstream(root + "/Update/" + name + ".txt") << src;
        g = std::make_unique<mg::Game>(root, root + "/save", nullptr);
        g->onTextLine = [this](const std::string& l) { lines.push_back(l); };
        std::string err;
        bool ok = g->start(err);
        if (!ok) std::printf("start failed: %s\n", err.c_str());
    }
    // Runs until the script ends, tapping through text.
    void run(int maxFrames = 10000) {
        for (int i = 0; i < maxFrames && !g->ended(); i++) {
            g->update(16);
            if (g->waitingForClick()) g->click();
        }
    }
};

static void testParse() {
    mg::ScriptFile f = mg::compileScript("t",
        "void main() {\n"
        "  // comment\n  /* block\n comment */\n"
        "  int x;\n  char Item[2];\n  x = 1 + 2 * 3;\n  Item[1] = \"a \\\"q\\\"\";\n"
        "  if (x == 7) Foo(1, \"s\", NULL, TRUE, -5, Line_WaitForInput, );\n"
        "  else if (x > 2) { Bar(); } else Baz();\n"
        "}\n#include \"x\"\nvoid Other() { }\n");
    CHECK(f.blocks.count("main") == 1);
    CHECK(f.blocks.count("Other") == 1);
    bool sawCall = false;
    for (auto& in : f.code)
        if (in.kind == mg::Instr::Call && in.expr.name == "Foo") {
            sawCall = true;
            CHECK_EQ(in.expr.args.size(), (size_t)6);
            CHECK_EQ(in.expr.args[4].ival, -5);
            CHECK_EQ(in.expr.args[5].ival, 2);
            CHECK(in.expr.args[2].kind == mg::Expr::Null);
        }
    CHECK(sawCall);
    bool threw = false;
    try { mg::compileScript("bad", "void main() { Foo( }"); } catch (const mg::ParseError&) { threw = true; }
    CHECK(threw);
}

static void testIfOnlyOneIsTrue() {
    // The engine takes the "then" branch only when the value is exactly 1.
    Fixture fx({{"init",
        "void main() {\n"
        "  if (2) { OutputLineAll(NULL, \"two\", Line_Continue); }\n"
        "  if (1) { OutputLineAll(NULL, \"one\", Line_Continue); }\n"
        "  if (GetGlobalFlag(GADVMode)) { OutputLineAll(NULL, \"adv\", Line_Continue); } else { OutputLineAll(NULL, \"nvl\", Line_Continue); }\n"
        "}\n"}});
    fx.run();
    CHECK_EQ(fx.lines.size(), (size_t)2);
    if (fx.lines.size() == 2) { CHECK_EQ(fx.lines[0], std::string("one")); CHECK_EQ(fx.lines[1], std::string("nvl")); }
}

static void testCallsAndSections() {
    Fixture fx({
        {"init", "void main() { CallScript(\"flow\"); OutputLineAll(NULL, \"back in init\", Line_Continue); }\n"},
        {"flow", "void main() { CallSection(\"A\"); OutputLineAll(NULL, \"after A\", Line_Continue); JumpSection(\"B\"); OutputLineAll(NULL, \"never\", Line_Continue); }\n"
                 "void A() { int v; v = 5; ModCallScriptSection(\"other\", \"Hello\"); }\n"
                 "void B() { OutputLineAll(NULL, \"in B\", Line_Continue); }\n"},
        {"other", "void main() { }\nvoid Hello() { OutputLineAll(NULL, \"hello\", Line_Continue); }\n"},
    });
    fx.run();
    std::vector<std::string> want = {"hello", "after A", "in B"}; // JumpSection drops the stack
    CHECK(fx.lines == want);
    CHECK(fx.g->errors.empty());
}

static void testFlagsAndVariables() {
    Fixture fx({{"init",
        "void main() {\n"
        "  StoreValueToLocalWork(ChapterNumber, 3);\n"
        "  int chapter;\n  chapter = LoadValueFromLocalWork(ChapterNumber);\n"
        "  SetLocalFlag(LOnikakushiDay, chapter);\n"
        "  if (GetGlobalFlag(GOnikakushiDay) < chapter) SetGlobalFlag(GOnikakushiDay, chapter);\n"
        "  SetGlobalFlag(GWatanagashiDay, 7);\n" // other chapters' day counters share slot 3
        "  char Item[2]; Item[0] = \"yes\"; Item[1] = \"no\"; Select(2, Item);\n"
        "  if (LoadValueFromLocalWork(SelectResult) == 1) { OutputLineAll(NULL, \"picked no\", Line_Continue); }\n"
        "}\n"}});
    for (int i = 0; i < 10; i++) fx.g->update(16);
    CHECK(fx.g->waitState() == mg::Wait::Ui);
    CHECK(fx.g->ui().kind == mg::UiRequest::Select);
    CHECK_EQ(fx.g->ui().choices.size(), (size_t)2);
    if (fx.g->ui().choices.size() == 2) CHECK_EQ(fx.g->ui().choices[1], std::string("no"));
    fx.g->uiDone(1);
    fx.run();
    CHECK_EQ(fx.g->flags.getLocal("LOnikakushiDay"), 3);
    CHECK_EQ(fx.g->flags.getGlobal("GOnikakushiDay"), 7);
    CHECK_EQ(fx.lines.size(), (size_t)1);
}

static void testTextModes() {
    Fixture fx({{"init",
        "void main() {\n"
        "  OutputLine(NULL, \"jp1\", NULL, \"Hello.\", Line_WaitForInput);\n"
        "  OutputLine(NULL, \"jp2\", NULL, \"World\", Line_Normal);\n"
        "  OutputLine(NULL, \"jp3\", NULL, \"Next\", Line_Continue);\n"
        "  Wait(1000);\n"
        "}\n"}});
    fx.g->update(16);
    CHECK(fx.g->waitingForClick());
    fx.g->click();                 // finishes typing
    CHECK(fx.g->waitingForClick());
    fx.g->click();                 // continues; WaitForInput keeps the text
    fx.g->update(16);
    CHECK_EQ(fx.g->text.en, std::string("Hello. World"));
    fx.g->click(); fx.g->click();  // Line_Normal clears after the tap
    fx.g->update(16);
    CHECK_EQ(fx.g->text.en, std::string("Next"));
    CHECK(fx.g->waitState() == mg::Wait::Time);
    fx.g->click();                 // first tap finishes typing "Next"
    CHECK(fx.g->waitState() == mg::Wait::Time);
    fx.g->click();                 // a tap skips Wait()
    fx.g->update(16);
    CHECK(fx.g->ended());
}

static void testAdvNameFormatAndTags() {
    CHECK_EQ(mg::visibleLength("<color=#fff>Rena</color>: hi"), 8);
    CHECK_EQ(mg::stripTags("<size=+4>Keiichi\n</size>Yo"), std::string("Keiichi\nYo"));
    CHECK_EQ(mg::visibleLength("\xE3\x81\x82\xE3\x81\x84"), 2); // two hiragana
    mg::TextBox t;
    t.nameFormat = "<size=+4>{0}\\n</size>";
    t.add("", "", "<color=#f00>Rena</color>", "", 3, true, 60, 0);
    t.add("", "", "", "Hi!", 0, true, 60, 0);
    CHECK_EQ(mg::stripTags(t.en), std::string("Rena\nHi!"));
}

static void testSceneMath() {
    mg::Scene s;
    s.drawLayer(5, "sprite/a", 160, 0, 40, false, 0, 0, 0, 0, 0, 0, 1000, true);
    CHECK(s.layers[5].active);
    CHECK(std::abs(s.layers[5].scale.at(0) - 0.9f) < 1e-4f); // z=40 -> 1 - 40/400
    CHECK(std::abs(s.layers[5].alpha.at(500) - 0.5f) < 1e-3f);
    CHECK(s.busy(500) && !s.busy(1000));
    s.drawLayer(40, "upper", 0, 0, 0, false, 0, 0, 0, 40, 0, 0, 0, true);
    s.drawScene("bg/new", "", 0.45f, 2000, 500);
    CHECK(!s.layers[5].active);   // ordinary layers go with the old scene
    CHECK(s.layers[40].active);   // priority >= 32 survives
    s.fadeLayer(40, 3000, 100);
    s.update(3200);
    CHECK(!s.layers[40].active);
}

static bool sameExpr(const mg::Expr& a, const mg::Expr& b) {
    if (a.kind != b.kind || a.ival != b.ival || a.name != b.name || a.args.size() != b.args.size()) return false;
    if (a.kind == mg::Expr::Math && a.op != b.op) return false;
    for (size_t i = 0; i < a.args.size(); i++) if (!sameExpr(a.args[i], b.args[i])) return false;
    return true;
}

// Every script: text -> compiled -> .mg bytes -> decoded must give the same program.
// Calls with fewer arguments than the command takes are padded with NULL in .mg, as the
// original compiler requires the full list; compare those by padding the text version too.
static int mgRoundTrip(const std::string& dir) {
    int files = 0, bad = 0;
    DIR* d = opendir(dir.c_str());
    if (!d) { std::printf("cannot open %s\n", dir.c_str()); return 1; }
    std::function<void(mg::Expr&)> pad = [&](mg::Expr& e) {
        for (auto& a : e.args) pad(a);
        if (e.kind == mg::Expr::Call) {
            int argc = mg::mgOpcodes()[mgtest::opcode(e.name)].second;
            while ((int)e.args.size() < argc) e.args.push_back(mg::Expr());
        }
    };
    while (dirent* e = readdir(d)) {
        std::string f = e->d_name;
        if (f.size() < 5 || f.substr(f.size() - 4) != ".txt") continue;
        std::ifstream in(dir + "/" + f);
        std::stringstream ss;
        ss << in.rdbuf();
        mg::ScriptFile a = mg::compileScript(f, ss.str());
        mg::ScriptFile b = mg::loadMg(f, mgtest::encode(a));
        for (auto& in2 : a.code) { pad(in2.expr); pad(in2.target); }
        bool same = a.code.size() == b.code.size() && a.blocks == b.blocks;
        for (size_t i = 0; same && i < a.code.size(); i++) {
            const mg::Instr &x = a.code[i], &y = b.code[i];
            same = x.kind == y.kind && x.jump == y.jump && x.type == y.type && x.name == y.name &&
                   x.size == y.size && sameExpr(x.expr, y.expr) && sameExpr(x.target, y.target);
            if (!same) std::printf("%s: instruction %zu differs\n", f.c_str(), i);
        }
        files++;
        if (!same) bad++;
    }
    closedir(d);
    std::printf("mg round trip: %d files, %d different\n", files, bad);
    return files > 0 && bad == 0 ? 0 : 1;
}

static void testMgReaderErrors() {
    bool threw = false;
    try { mg::loadMg("x", "MGSC\x02\0\0\0"); } catch (const mg::ParseError&) { threw = true; }
    CHECK(threw);
    // A tiny program: main() { Wait(5); }
    mg::ScriptFile f = mg::compileScript("t", "void main() { Wait(5); }");
    mg::ScriptFile g = mg::loadMg("t", mgtest::encode(f));
    CHECK_EQ(g.code.size(), (size_t)2);
    CHECK(g.code[0].kind == mg::Instr::Call && g.code[0].expr.name == "Wait" && g.code[0].expr.args[0].ival == 5);
    CHECK_EQ(g.blocks["main"], 0);
}

int main(int argc, char** argv) {
    if (argc == 3 && std::string(argv[1]) == "--mg-roundtrip") return mgRoundTrip(argv[2]);
    std::vector<std::pair<const char*, std::function<void()>>> tests = {
        {"parse", testParse}, {"if==1", testIfOnlyOneIsTrue}, {"calls", testCallsAndSections},
        {"flags", testFlagsAndVariables}, {"text", testTextModes}, {"adv", testAdvNameFormatAndTags},
        {"scene", testSceneMath}, {"mg", testMgReaderErrors},
    };
    for (auto& [name, fn] : tests) fn();
    std::printf("%d checks, %d failures\n", checks, failures);
    return failures ? 1 : 0;
}
