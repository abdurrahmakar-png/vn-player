#include "game.h"

#include <sys/stat.h>

#include <cstdlib>
#include <fstream>
#include <sstream>

#include "mgfile.h"
#include "util.h"

namespace mg {

int Value::asInt() const {
    if (type == Int) return i;
    if (type == Str) return std::atoi(s.c_str());
    return 0;
}

static bool readFile(const std::string& path, std::string& out) {
    std::ifstream f(path, std::ios::binary);
    if (!f) return false;
    std::stringstream ss;
    ss << f.rdbuf();
    out = ss.str();
    return true;
}

static bool writeFile(const std::string& path, const std::string& data) {
    std::string tmp = path + ".tmp";
    {
        std::ofstream f(tmp, std::ios::binary | std::ios::trunc);
        if (!f) return false;
        f << data;
        if (!f) return false;
    }
    return std::rename(tmp.c_str(), path.c_str()) == 0;
}

static std::string parentDir(const std::string& p) {
    std::string s = p;
    while (s.size() > 1 && s.back() == '/') s.pop_back();
    size_t k = s.rfind('/');
    return k == std::string::npos ? "." : s.substr(0, k);
}

Game::Game(const std::string& streamingAssets, const std::string& saveDirectory, std::unique_ptr<AudioBackend> audio)
    : assets(streamingAssets), saveDir(saveDirectory), audio_(std::move(audio)) {
    for (int& c : voiceChar) c = -1;
    if (!audio_) audio_ = std::make_unique<SilentAudio>();
    while (saveDir.size() > 1 && saveDir.back() == '/') saveDir.pop_back();
    adv_.nameFormat = "<size=+4>{0}\\n</size>";
}

bool Game::start(std::string& error) {
    // Same sources and order as the original engine: compiled scripts first, then text scripts,
    // a later source replacing an earlier one of the same name (07th-Mod ships Update/*.txt,
    // the Steam release CompiledScripts/*.mg).
    const std::pair<const char*, const char*> sources[] = {
        {"CompiledScripts", ".mg"}, {"CompiledUpdateScripts", ".mg"}, {"Scripts", ".txt"}, {"Update", ".txt"}};
    std::string summary;
    for (auto& [dir, ext] : sources) {
        int loaded = 0;
        std::string extLen = ext;
        for (auto& f : assets.listFiles(dir)) {
            if (f.size() <= extLen.size() || lower(f.substr(f.size() - extLen.size())) != ext) continue;
            std::string src;
            if (!readFile(assets.find(std::string(dir) + "/" + f), src)) continue;
            std::string name = lower(f.substr(0, f.size() - extLen.size()));
            try {
                scripts_[name] = extLen == ".mg" ? loadMg(name, src) : compileScript(name, src);
                loaded++;
            } catch (const ParseError& e) {
                errors.push_back(fmt("%s/%s: line %d: %s", dir, f.c_str(), e.line, e.message.c_str()));
                MG_ERROR("Script error in %s/%s line %d: %s", dir, f.c_str(), e.line, e.message.c_str());
            }
        }
        if (loaded) summary += fmt(" %s: %d", dir, loaded);
    }
    if (scripts_.empty()) {
        error = "No scripts found in " + assets.root() +
                ". Expected CompiledScripts/*.mg (Steam release) or Update/*.txt (07th-Mod).";
        return false;
    }
    MG_INFO("Loaded %zu scripts from %s (%s )", scripts_.size(), assets.root().c_str(), summary.c_str());

    std::string dataDir = parentDir(assets.root());
    if (!assets.find("tips.json").empty()) loadTips(assets.find("tips.json"));
    else loadTips(dataDir + "/tips.json");
    loadGlobals();

    std::string entry = scripts_.count("init") ? "init" : "flow";
    if (!scripts_.count(entry)) {
        error = "Neither init.txt nor flow.txt was found in the scripts folder.";
        return false;
    }
    cur_ = Frame{entry, scripts_[entry].blocks.count("main") ? scripts_[entry].blocks["main"] : 0};
    return true;
}

void Game::loadTips(const std::string& path) {
    std::string src;
    if (!readFile(path, src)) return;
    std::string err;
    Json j = Json::parse(src, &err);
    if (!err.empty()) { MG_WARN("tips.json: %s", err.c_str()); return; }
    for (auto& [arc, list] : j.members()) {
        for (auto& t : list.items()) {
            Tip tip;
            tip.id = t["Id"].integer();
            tip.script = lower(t["Script"].str(""));
            tip.title = t["Title"].str("");
            tip.titleJp = t["TitleJp"].str("");
            tip.unlockChapter = t["UnlockChapter"].integer();
            tips.push_back(tip);
        }
    }
    MG_INFO("Loaded %zu tips", tips.size());
}

void Game::loadGlobals() {
    std::string src;
    if (saveDir.empty() || !readFile(saveDir + "/global.json", src)) return;
    Json j = Json::parse(src);
    for (auto& [k, v] : j["flags"].members()) flags.global()[std::atoi(k.c_str())] = v.integer();
    flags.clearGlobalsDirty();
}

void Game::saveGlobals() {
    if (saveDir.empty()) return;
    mkdir(saveDir.c_str(), 0755);
    Json j = Json::object();
    Json f = Json::object();
    for (auto& [k, v] : flags.global()) f.set(std::to_string(k), Json(v));
    j.set("flags", f);
    if (writeFile(saveDir + "/global.json", j.dump())) flags.clearGlobalsDirty();
}

int Game::messageSpeed() {
    if (speedOverride >= 0) return speedOverride;
    return std::clamp(flags.getGlobal("GMessageSpeed"), 0, 100);
}

void Game::error(const std::string& msg) {
    std::string where = fmt("%s.txt (statement %d): ", cur_.file.c_str(), cur_.pc - 1);
    errors.push_back(where + msg);
    MG_ERROR("%s%s", where.c_str(), msg.c_str());
}

// ---------------------------------------------------------------- time, waits and input

void Game::update(double dtMs) {
    if (wait_ == Wait::Ended) return;
    now_ += dtMs;
    scene.update(now_);
    if (skipping_ && wait_ != Wait::Ui) {
        text.finishTyping();
        scene.finishAll(now_);
        if (wait_ == Wait::Click) {
            if (text.lastMode() == LineNormal) text.clear();
            wait_ = Wait::None;
        } else if (wait_ == Wait::Time || wait_ == Wait::Typing || wait_ == Wait::Actions || wait_ == Wait::Slot) {
            wait_ = Wait::None;
        }
    }
    resolveWait();
    runScript();
    if (flags.globalsDirty() && ((long long)now_ % 2000) < (long long)dtMs + 1) saveGlobals();
}

bool Game::resolveWait() {
    switch (wait_) {
    case Wait::Time: if (now_ >= waitUntil_) wait_ = Wait::None; break;
    case Wait::Typing: if (!text.typing(now_)) wait_ = Wait::None; break;
    case Wait::Actions: if (!scene.busy(now_)) wait_ = Wait::None; break;
    case Wait::Slot: if (!audio_->playing(waitSlot_)) wait_ = Wait::None; break;
    case Wait::Click:
        if (auto_ && !text.typing(now_)) {
            // Auto mode: wait for the voice to finish, then a pause that scales with GAutoSpeed.
            bool voice = false;
            for (int s = kVoiceBase; s < kVoiceBase + kVoiceCount; s++) voice |= audio_->playing(s);
            if (voice) { autoAt_ = -1; break; }
            if (autoAt_ < 0) autoAt_ = now_ + 500 + (100 - flags.getGlobal("GAutoSpeed")) * 20;
            if (now_ >= autoAt_) { autoAt_ = -1; click(); }
        }
        break;
    default: break;
    }
    return wait_ == Wait::None;
}

void Game::click() {
    if (wait_ == Wait::Ui || wait_ == Wait::Ended || !inputEnabled) return;
    if (text.typing(now_)) {
        text.finishTyping();
        if (wait_ == Wait::Typing) wait_ = Wait::None;
        return;
    }
    switch (wait_) {
    case Wait::Click:
        if (text.lastMode() == LineNormal) text.clear();
        if (flags.getGlobal("GCutVoiceOnClick"))
            for (int s = kVoiceBase; s < kVoiceBase + kVoiceCount; s++) audio_->stop(s, 0);
        scene.finishAll(now_);
        wait_ = Wait::None;
        break;
    case Wait::Time:
    case Wait::Actions:
    case Wait::Typing:
        scene.finishAll(now_);
        wait_ = Wait::None;
        break;
    default: break;
    }
    runScript();
}

void Game::waitTime(double ms) {
    if (ms <= 0 || skipping_) return;
    waitUntil_ = now_ + ms;
    wait_ = Wait::Time;
}

void Game::waitText(int mode) {
    if (skipping_) {
        text.finishTyping();
        if (mode == LineNormal) text.clear();
        return;
    }
    if (mode == LineNormal || mode == LineWaitForInput) wait_ = Wait::Click;
    else if (mode == LineContinueAfterTyping && text.typing(now_)) wait_ = Wait::Typing;
    autoAt_ = -1;
}

void Game::waitUi(UiRequest req) {
    ui_ = std::move(req);
    wait_ = Wait::Ui;
}

// Meanings of `result` per screen:
//  Title:          0 start (continue the script)   -1 quit
//  ChapterPreview: 1 play                          0 back to title
//  ChapterScreen:  0 continue to next chapter      1 view tips (this chapter)
//  Tips:           k >= 0 read tip k (index into `tips`)   -1 close
//  Extras:         -1 close                        1 all tips (global)
//  Select:         index of the chosen option
//  LanguagePrompt: 1 English                       0 Japanese
void Game::uiDone(int result) {
    if (wait_ != Wait::Ui) return;
    UiRequest req = ui_;
    ui_ = UiRequest();
    wait_ = Wait::None;
    switch (req.kind) {
    case UiRequest::Title:
        if (result < 0) { wait_ = Wait::Ended; return; }
        break;
    case UiRequest::ChapterPreview:
        flags.setLocal("LOCALWORK_NO_RESULT", result == 1 ? 1 : 0);
        break;
    case UiRequest::ChapterScreen:
        if (result == 1) {
            flags.setLocal("TipsMode", 4); // ShowTips(1): this chapter's tips
            flags.setLocal("LOCALWORK_NO_RESULT", 1);
        } else {
            flags.setLocal("LOCALWORK_NO_RESULT", 0);
        }
        break;
    case UiRequest::Tips:
        if (result >= 0 && result < (int)tips.size() && scripts_.count(tips[result].script)) {
            repeatCurrentInstruction(); // show the tips list again after the tip
            callScript(tips[result].script, "main");
        } else {
            flags.setLocal("TipsMode", req.arg == 2 ? 1 : 2);
            flags.setLocal("LOCALWORK_NO_RESULT", 1);
        }
        break;
    case UiRequest::Extras:
        if (result == 1) {
            flags.setLocal("TipsMode", 5);
            flags.setLocal("LOCALWORK_NO_RESULT", 1);
        } else {
            flags.setLocal("TipsMode", 0);
            flags.setLocal("LOCALWORK_NO_RESULT", 0);
        }
        break;
    case UiRequest::Select:
        flags.setLocal("SelectResult", std::max(0, result));
        break;
    case UiRequest::LanguagePrompt:
        flags.setGlobal("GLanguage", result == 0 ? 0 : 1);
        break;
    case UiRequest::None: break;
    }
    runScript();
}

// ---------------------------------------------------------------- interpreter

void Game::runScript() {
    long long budget = 2000000; // instructions per frame before we call it an endless loop
    while (wait_ == Wait::None && budget-- > 0) step();
    if (budget < 0) {
        error("script did not stop running (endless loop?)");
        wait_ = Wait::Ended;
    }
}

void Game::step() {
    auto it = scripts_.find(cur_.file);
    if (it == scripts_.end() || cur_.pc < 0 || cur_.pc >= (int)it->second.code.size()) {
        ret();
        return;
    }
    const Instr& in = it->second.code[cur_.pc++];
    instructionsRun++;
    switch (in.kind) {
    case Instr::Call: execCall(in.expr, nullptr); break;
    case Instr::If:
        // The engine treats only the value 1 as true.
        if (evalInt(in.expr) != 1) cur_.pc = in.jump;
        break;
    case Instr::Jump: cur_.pc = in.jump; break;
    case Instr::Decl:
        vars.declare(in.name, in.type == "char" || in.type == "string", in.size, (int)stack_.size());
        break;
    case Instr::Assign: {
        Variable* v = vars.get(in.target.name);
        if (!v) {
            // Assigning to a flag name (not used by the games, but cheap to support).
            if (flags.known(in.target.name)) flags.setLocal(in.target.name, evalInt(in.expr));
            else error("assignment to undeclared variable " + in.target.name);
            break;
        }
        int idx = in.target.args.empty() ? 0 : evalInt(in.target.args[0]);
        if (v->isString) {
            if (idx >= 0 && idx < (int)v->strs.size()) v->strs[idx] = evalStr(in.expr);
        } else if (idx >= 0 && idx < (int)v->ints.size()) {
            v->ints[idx] = evalInt(in.expr);
        }
        break;
    }
    case Instr::Return: ret(); break;
    }
}

void Game::ret() {
    if (stack_.empty()) {
        MG_INFO("Script finished");
        wait_ = Wait::Ended;
        return;
    }
    cur_ = stack_.back();
    stack_.pop_back();
    vars.dropAbove((int)stack_.size());
}

void Game::callScript(const std::string& file, const std::string& block) {
    std::string f = lower(file);
    auto it = scripts_.find(f);
    if (it == scripts_.end()) { error("script not found: " + file); return; }
    auto b = it->second.blocks.find(block);
    if (b == it->second.blocks.end()) { error("block not found: " + file + "/" + block); return; }
    stack_.push_back(cur_);
    cur_ = Frame{f, b->second};
}

void Game::jumpScript(const std::string& file, const std::string& block) {
    std::string f = lower(file);
    auto it = scripts_.find(f);
    if (it == scripts_.end()) { error("script not found: " + file); return; }
    auto b = it->second.blocks.find(block);
    if (b == it->second.blocks.end()) { error("block not found: " + file + "/" + block); return; }
    stack_.clear();
    vars.dropAbove(0);
    cur_ = Frame{f, b->second};
}

void Game::execCall(const Expr& call, Value* result) {
    auto& table = commandTable();
    auto it = table.find(call.name);
    if (it == table.end()) {
        if (unknownCommands.insert(call.name).second) MG_WARN("Unknown command %s (ignored)", call.name.c_str());
        if (result) *result = Value();
        return;
    }
    Value v = it->second(*this, call.args);
    if (result) *result = std::move(v);
}

Value Game::eval(const Expr& e) {
    switch (e.kind) {
    case Expr::Null: return Value();
    case Expr::Int: return Value::of(e.ival);
    case Expr::Str: return Value::of(e.name);
    case Expr::Call: { Value v; execCall(e, &v); return v; }
    case Expr::Math: {
        int a = evalInt(e.args[0]), b = evalInt(e.args[1]);
        switch (e.op) {
        case MathOp::Eq: return Value::of(a == b ? 1 : 0);
        case MathOp::Ne: return Value::of(a != b ? 1 : 0);
        case MathOp::Le: return Value::of(a <= b ? 1 : 0);
        case MathOp::Ge: return Value::of(a >= b ? 1 : 0);
        case MathOp::Lt: return Value::of(a < b ? 1 : 0);
        case MathOp::Gt: return Value::of(a > b ? 1 : 0);
        case MathOp::Add: return Value::of(a + b);
        case MathOp::Sub: return Value::of(a - b);
        case MathOp::Mul: return Value::of(a * b);
        case MathOp::Div: return Value::of(b == 0 ? 0 : a / b);
        case MathOp::Mod: return Value::of(b == 0 ? 0 : a % b);
        }
        return Value();
    }
    case Expr::Var: {
        if (Variable* v = vars.get(e.name)) {
            int idx = e.args.empty() ? 0 : evalInt(e.args[0]);
            if (v->isString) return idx >= 0 && idx < (int)v->strs.size() ? Value::of(v->strs[idx]) : Value();
            return idx >= 0 && idx < (int)v->ints.size() ? Value::of(v->ints[idx]) : Value();
        }
        if (flags.known(e.name)) return Value::of(flags.getLocal(e.name));
        if (warnedUnknown_.insert(e.name).second) MG_WARN("Unknown variable %s (treated as 0)", e.name.c_str());
        return Value();
    }
    }
    return Value();
}

std::string Game::evalStr(const Expr& e) { return eval(e).asStr(); }

void Game::touchImage(const std::string& name) {
    if (!trackAssets || name.empty()) return;
    assets.artset = flags.getGlobal("GArtStyle");
    assets.findImage(name, !english());
}

std::string Game::bgmFolders() {
    int i = flags.getGlobal("GAltBGM");
    return i >= 0 && i < (int)bgmSets.size() ? bgmSets[i] : "BGM";
}

std::string Game::seFolders() {
    int i = flags.getGlobal("GAltSE");
    return i >= 0 && i < (int)seSets.size() ? seSets[i] : "SE";
}

float Game::slotVolume(int slot, int scriptVolume) {
    const char* type = slot < kVoiceBase ? "GBGMVolume" : slot < kSeBase ? "GVoiceVolume" : "GSEVolume";
    float v = std::clamp(scriptVolume / 128.0f, 0.0f, 1.0f) * std::clamp(flags.getGlobal(type), 0, 100) / 100.0f;
    return v;
}

void Game::playAudio(int slot, const std::string& folders, const std::string& name, int volume, bool loop,
                     double fadeInMs) {
    if (slot < 0 || slot >= kSlotCount) return;
    std::string path = assets.findAudio(folders, name);
    slots[slot] = SlotState{name, path, volume, loop};
    audio_->play(slot, path, slotVolume(slot, volume), loop, fadeInMs);
}

} // namespace mg
