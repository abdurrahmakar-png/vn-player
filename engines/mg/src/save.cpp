// Save / load. Saves are JSON files in the save dir: save_<slot>.json.
#include <sys/stat.h>

#include <ctime>
#include <fstream>
#include <sstream>

#include "game.h"
#include "util.h"

namespace mg {
namespace {

Json layerToJson(const Layer& l) {
    Json j = Json::object();
    j.set("tex", l.tex);
    j.set("x", (double)l.x.to);
    j.set("y", (double)l.y.to);
    j.set("scale", (double)l.scale.to);
    j.set("alpha", (double)l.alpha.to);
    j.set("angle", (double)l.angle.to);
    j.set("priority", l.priority);
    j.set("centered", l.centered);
    j.set("shader", l.shader);
    j.set("filter", l.filter);
    j.set("filterAlpha", l.filterAlpha);
    j.set("lipChar", l.lipChar);
    j.set("lipPrefix", l.lipPrefix);
    return j;
}

void layerFromJson(Layer& l, const Json& j) {
    l.reset();
    l.active = true;
    l.tex = j["tex"].str("");
    l.x.set((float)j["x"].num());
    l.y.set((float)j["y"].num());
    l.scale.set((float)j["scale"].num(1));
    l.alpha.set((float)j["alpha"].num(1));
    l.angle.set((float)j["angle"].num());
    l.priority = j["priority"].integer();
    l.centered = j["centered"].boolean(true);
    l.shader = j["shader"].integer();
    l.filter = j["filter"].str("");
    l.filterAlpha = j["filterAlpha"].integer(256);
    l.lipChar = j["lipChar"].integer(-1);
    l.lipPrefix = j["lipPrefix"].str("");
}

Json flagsToJson(const std::map<int, int>& m) {
    Json j = Json::object();
    for (auto& [k, v] : m) j.set(std::to_string(k), v);
    return j;
}

std::string firstWords(const std::string& s) {
    std::string t;
    for (size_t i = 0; i < s.size() && t.size() < 90; i++) {
        if (s[i] == '<') { size_t e = s.find('>', i); if (e != std::string::npos) { i = e; continue; } }
        t += s[i] == '\n' ? ' ' : s[i];
    }
    return t;
}

} // namespace

void Game::takeSnapshot() {
    Json j = Json::object();
    j.set("version", 1);
    // Resume at the OutputLine being executed (its pc was already advanced).
    Json stack = Json::array();
    for (auto& f : stack_) {
        Json fr = Json::object();
        fr.set("file", f.file);
        fr.set("pc", f.pc);
        stack.push(fr);
    }
    j.set("stack", stack);
    j.set("file", cur_.file);
    j.set("pc", cur_.pc - 1);
    j.set("flags", flagsToJson(flags.local()));
    Json vars = Json::object();
    for (auto& [name, v] : this->vars.all()) {
        Json vj = Json::object();
        vj.set("scope", v.scope);
        vj.set("string", v.isString);
        Json vals = Json::array();
        if (v.isString) for (auto& s : v.strs) vals.push(s);
        else for (int i : v.ints) vals.push(i);
        vj.set("values", vals);
        vars.set(name, vj);
    }
    j.set("vars", vars);
    Json layers = Json::object();
    for (int i = 0; i < kLayerCount; i++) {
        const Layer& l = scene.layers[i];
        if (l.active && !l.removeWhenDone && !l.tex.empty()) layers.set(std::to_string(i), layerToJson(l));
    }
    j.set("bg", scene.bg.tex);
    j.set("layers", layers);
    if (scene.face.active && !scene.face.removeWhenDone) j.set("face", layerToJson(scene.face));
    if (scene.film.active && !scene.film.removeWhenDone) {
        Json f = Json::object();
        f.set("type", scene.film.type);
        f.set("r", scene.film.r);
        f.set("g", scene.film.g);
        f.set("b", scene.film.b);
        f.set("style", scene.film.style);
        f.set("power", (double)scene.film.power.to);
        j.set("film", f);
    }
    Json bgm = Json::object();
    for (int s = kBgmBase; s < kBgmBase + kBgmCount; s++)
        if (!slots[s].name.empty()) {
            Json b = Json::object();
            b.set("name", slots[s].name);
            b.set("volume", slots[s].scriptVolume);
            bgm.set(std::to_string(s), b);
        }
    j.set("bgm", bgm);
    j.set("speedOverride", speedOverride);
    j.set("savePointJp", savePointJp);
    j.set("savePointEn", savePointEn);
    snapshot_ = j;
    snapshotsTaken++;
}

bool Game::save(const std::string& slot) {
    if (!canSave()) return false;
    Json j = snapshot_;
    j.set("time", (double)std::time(nullptr));
    // Description: the chapter (from the last SavePoint) and the start of the current page.
    std::string chapter = english() ? savePointEn : savePointJp;
    j.set("description", (chapter.empty() ? std::string() : chapter + ": ") + firstWords(english() ? text.en : text.jp));
    mkdir(saveDir.c_str(), 0755);
    std::string path = saveDir + "/save_" + slot + ".json";
    std::ofstream f(path + ".tmp", std::ios::binary | std::ios::trunc);
    f << j.dump();
    f.close();
    if (!f || std::rename((path + ".tmp").c_str(), path.c_str()) != 0) {
        MG_ERROR("Could not write %s", path.c_str());
        return false;
    }
    saveGlobals();
    MG_INFO("Saved slot %s", slot.c_str());
    return true;
}

SaveInfo Game::saveInfo(const std::string& slot) {
    SaveInfo info;
    info.slot = slot;
    std::ifstream f(saveDir + "/save_" + slot + ".json", std::ios::binary);
    if (!f) return info;
    std::stringstream ss;
    ss << f.rdbuf();
    Json j = Json::parse(ss.str());
    if (j.isNull()) return info;
    info.exists = true;
    info.time = (long long)j["time"].num();
    info.description = j["description"].str("");
    return info;
}

bool Game::load(const std::string& slot) {
    std::ifstream f(saveDir + "/save_" + slot + ".json", std::ios::binary);
    if (!f) return false;
    std::stringstream ss;
    ss << f.rdbuf();
    std::string err;
    Json j = Json::parse(ss.str(), &err);
    std::string file = j["file"].str("");
    if (!err.empty() || !scripts_.count(file)) {
        MG_ERROR("Save %s is unreadable or from another game (%s)", slot.c_str(), err.c_str());
        return false;
    }
    // Script position.
    stack_.clear();
    for (auto& fr : j["stack"].items()) stack_.push_back(Frame{fr["file"].str(""), fr["pc"].integer()});
    cur_ = Frame{file, j["pc"].integer()};
    flags.local().clear();
    for (auto& [k, v] : j["flags"].members()) flags.local()[std::atoi(k.c_str())] = v.integer();
    vars.clear();
    for (auto& [name, vj] : j["vars"].members()) {
        auto& items = vj["values"].items();
        vars.declare(name, vj["string"].boolean(), (int)items.size(), vj["scope"].integer());
        Variable* v = vars.get(name);
        for (size_t i = 0; i < items.size(); i++) {
            if (v->isString) v->strs[i] = items[i].str("");
            else v->ints[i] = items[i].integer();
        }
    }
    // Scene.
    scene = Scene();
    scene.bg.tex = j["bg"].str("black");
    for (auto& [k, lj] : j["layers"].members()) {
        int i = std::atoi(k.c_str());
        if (i >= 0 && i < kLayerCount) layerFromJson(scene.layers[i], lj);
    }
    if (j.has("face")) layerFromJson(scene.face, j["face"]);
    if (j.has("film")) {
        const Json& fj = j["film"];
        scene.drawFilm(fj["type"].integer(), fj["r"].integer(), fj["g"].integer(), fj["b"].integer(),
                       (float)fj["power"].num(), fj["style"].integer(), now_, 0);
    }
    scene.transition.serial++;
    // Audio: stop everything, restart the music that was playing.
    for (int s = 0; s < kSlotCount; s++) { audio_->stop(s, 0); slots[s] = SlotState(); voiceChar[s] = -1; }
    for (auto& [k, b] : j["bgm"].members())
        playAudio(std::atoi(k.c_str()), bgmFolders(), b["name"].str(""), b["volume"].integer(), true, 500);
    speedOverride = j["speedOverride"].integer(-1);
    savePointJp = j["savePointJp"].str("");
    savePointEn = j["savePointEn"].str("");
    text.clear();
    ui_ = UiRequest();
    wait_ = Wait::None;
    skipping_ = false;
    auto_ = false;
    inputEnabled = savingEnabled = skipEnabled = interfaceEnabled = true;
    snapshot_ = Json();
    MG_INFO("Loaded slot %s (%s:%d)", slot.c_str(), file.c_str(), cur_.pc);
    return true;
}

} // namespace mg
