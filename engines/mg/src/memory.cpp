#include "memory.h"

#include <regex>

namespace mg {

Flags::Flags() {
    // Flag name -> ID table of the MangaGamer engine (with the 07th-Mod additions).
    // Local and global flags are separate tables that share these IDs.
    ids_ = {
        {"LOCALWORK_NO_RESULT", 0}, {"TipsMode", 1}, {"SelectResult", 2}, {"ChapterNumber", 10},
        {"LOnikakushiDay", 30}, {"LTextFade", 31},
        {"GFlag_FirstPlay", 0}, {"GFlag_GameClear", 1}, {"GQsaveNum", 2}, {"GOnikakushiDay", 3},
        {"GHighestChapter", 3}, {"GMessageSpeed", 10}, {"GAutoSpeed", 11}, {"GAutoAdvSpeed", 12},
        {"GUsePrompts", 13}, {"GSlowSkip", 14}, {"GSkipUnread", 15}, {"GClickDuringAuto", 16},
        {"GRightClickMenu", 17}, {"GWindowOpacity", 18}, {"GVoiceVolume", 19}, {"GBGMVolume", 20},
        {"GSEVolume", 21}, {"GCutVoiceOnClick", 22}, {"GUseSystemSound", 23}, {"GLanguage", 24},
        {"GVChie", 30}, {"GVEiji", 31}, {"GVKana", 32}, {"GVKira", 33}, {"GVMast", 34}, {"GVMura", 35},
        {"GVRiho", 36}, {"GVRmn_", 37}, {"GVSari", 38}, {"GVTika", 39}, {"GVYayo", 40}, {"GVOther", 41},
        {"GArtStyle", 50}, {"GHideButtons", 51},
        {"GADVMode", 500}, {"GLinemodeSp", 501}, {"GCensor", 502}, {"GEffectExtend", 503},
        {"GAltBGM", 504}, {"GAltSE", 505}, {"GAltBGMflow", 506}, {"GAltSEflow", 507}, {"GAltVoice", 508},
        {"GAltVoicePriority", 509}, {"GCensorMaxNum", 510}, {"GEffectExtendMaxNum", 511},
        {"GAltBGMflowMaxNum", 512}, {"GAltSEflowMaxNum", 513}, {"GMOD_SETTING_LOADER", 514},
        {"GFlagForTest1", 515}, {"GFlagForTest2", 516}, {"GFlagForTest3", 517}, {"NVL_in_ADV", 518},
        {"LFlagMonitor", 519}, {"DisableModHotkey", 520}, {"GMOD_DEBUG_MODE", 521}, {"GLipSync", 522},
        {"GVideoOpening", 523}, {"GChoiceMode", 524}, {"GHideCG", 525}, {"GRyukishiMode", 526},
        {"GStretchBackgrounds", 527}, {"GBackgroundSet", 528}, {"GAudioSet", 529},
        {"GRyukishiMode43Aspect", 530}, {"GRyukishiMode43CGScalingMode", 531},
    };
    const std::pair<const char*, int> defaults[] = {
        {"GMessageSpeed", 60}, {"GAutoSpeed", 50}, {"GAutoAdvSpeed", 50}, {"GWindowOpacity", 50},
        {"GUsePrompts", 1}, {"GRightClickMenu", 1}, {"GVoiceVolume", 75}, {"GBGMVolume", 50},
        {"GSEVolume", 50}, {"GUseSystemSound", 1}, {"GLanguage", 1}, {"GVChie", 1}, {"GVEiji", 1},
        {"GVKana", 1}, {"GVKira", 1}, {"GVMast", 1}, {"GVMura", 1}, {"GVRiho", 1}, {"GVRmn_", 1},
        {"GVSari", 1}, {"GVTika", 1}, {"GVYayo", 1}, {"GVOther", 1}, {"GArtStyle", 1}, {"GLipSync", 1},
    };
    for (auto& d : defaults) global_[ids_[d.first]] = d.second;
    resetLocals();
    globalsDirty_ = false;
}

int Flags::id(const std::string& name) {
    auto it = ids_.find(name);
    if (it != ids_.end()) return it->second;
    // Other chapters name their day counters after the arc (LWatanagashiDay, GTatarigoroshiDay...);
    // the engine keeps them at the same slots as Onikakushi's.
    static const std::regex localDay("^L[A-Za-z]+Day$"), globalDay("^G[A-Za-z]+Day$");
    int v = std::regex_match(name, localDay) ? 30 : std::regex_match(name, globalDay) ? 3 : nextId_++;
    ids_[name] = v;
    return v;
}

void Flags::setGlobal(const std::string& n, int v) {
    int k = id(n);
    auto it = global_.find(k);
    if (it == global_.end() || it->second != v) globalsDirty_ = true;
    global_[k] = v;
}

void Flags::resetLocals() {
    local_.clear();
    for (int i = 0; i < 11; i++) local_[i] = 0;
    local_[id("LTextFade")] = 1;
    local_[id("NVL_in_ADV")] = 0;
    local_[id("DisableModHotkey")] = 0;
    local_[id("LFlagMonitor")] = 0;
}

void Variables::declare(const std::string& name, bool isString, int size, int scope) {
    Variable v;
    v.scope = scope;
    v.isString = isString;
    int n = size > 0 ? size : 1;
    if (isString) v.strs.assign(n, std::string());
    else v.ints.assign(n, 0);
    vars_[name] = std::move(v); // redeclaring (re-entering a block) resets it
}

Variable* Variables::get(const std::string& name) {
    auto it = vars_.find(name);
    return it == vars_.end() ? nullptr : &it->second;
}

void Variables::dropAbove(int scope) {
    for (auto it = vars_.begin(); it != vars_.end();) {
        if (it->second.scope > scope) it = vars_.erase(it);
        else ++it;
    }
}

} // namespace mg
