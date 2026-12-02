#include "menus.h"

#include <algorithm>
#include <cstdio>
#include <ctime>

#include "util.h"

namespace mg {
namespace {
const uint32_t kPanel = 0x000000C0, kButton = 0x1E2A44E0, kButtonHi = 0x3A5A9AF0, kBorder = 0x9FB4E0C0,
               kText = 0xFFFFFFFF, kDim = 0xB8C0D0FF;
}

void Menus::button(float x, float y, float w, float h, const std::string& label, std::function<void()> action,
                   bool highlight) {
    buttons_.push_back({x, y, w, h, label, std::move(action), highlight});
}

void Menus::column(Renderer& r, float cx, float top, float w, float h, float gap,
                   const std::vector<std::pair<std::string, std::function<void()>>>& items) {
    float y = top;
    for (auto& [label, act] : items) {
        button(cx - w / 2, y, w, h, label, act);
        y += h + gap;
    }
}

void Menus::drawButtons(Renderer& r) {
    for (auto& b : buttons_) {
        r.rect(b.x, b.y, b.w, b.h, b.highlight ? kButtonHi : kButton);
        r.border(b.x, b.y, b.w, b.h, 2, kBorder);
        if (!b.label.empty()) r.label(b.label, b.x + 8, b.y, b.w - 16, b.h, std::min(30.0f, b.h * 0.5f), kText);
    }
    for (auto& q : textQueue_) r.drawText(q.layout, q.x, q.y);
    textQueue_.clear();
}

std::vector<int> Menus::visibleTips(Game& g, int mode) {
    int day = mode == 2 ? g.flags.getGlobal("GOnikakushiDay") : g.flags.getLocal("LOnikakushiDay");
    std::vector<int> out;
    for (size_t i = 0; i < g.tips.size(); i++) {
        const Tip& t = g.tips[i];
        if (mode == 1 ? t.unlockChapter == day : t.unlockChapter <= day) out.push_back((int)i);
    }
    return out;
}

void Menus::draw(Renderer& r, Game& g) {
    buttons_.clear();
    textQueue_.clear();
    if (sys_ == Sys::Main) drawSystemMenu(r, g);
    else if (sys_ == Sys::History) drawHistory(r, g);
    else if (sys_ == Sys::Save || sys_ == Sys::Load) drawSlots(r, g, sys_ == Sys::Save);
    else if (g.waitState() == Wait::Ui) drawGameScreen(r, g);
    drawButtons(r);
    if (!notice_.empty() && g.now() < noticeUntil_) {
        float W = r.uiW();
        r.rect(W / 2 - 220, 640, 440, 50, 0x000000D0);
        r.label(notice_, W / 2 - 220, 640, 440, 50, 26, kText);
    }
}

void Menus::drawSlots(Renderer& r, Game& g, bool saving) {
    bool en = g.english();
    float W = r.uiW();
    r.rect(0, 0, W, 720, 0x000000E0);
    r.label(saving ? (en ? "Save" : "セーブ") : (en ? "Load" : "ロード"), 0, 14, W, 56, 38, kText);
    const int perPage = 8, pages = 4;
    slotPage_ = std::clamp(slotPage_, 0, pages - 1);
    float colW = (W - 120) / 2;
    for (int k = 0; k < perPage; k++) {
        int n = slotPage_ * perPage + k + 1;
        char id[8];
        std::snprintf(id, sizeof id, "%02d", n);
        SaveInfo info = g.saveInfo(id);
        float x = 40 + (k % 2) * (colW + 40), y = 85 + (k / 2) * 128;
        std::string text = std::string(en ? "Slot " : "スロット ") + id + "\n";
        if (info.exists) {
            char when[32];
            std::time_t t = (std::time_t)info.time;
            std::strftime(when, sizeof when, "%Y-%m-%d %H:%M", std::localtime(&t));
            text += std::string(when) + "\n" + info.description;
        } else {
            text += en ? "(empty)" : "（空き）";
        }
        std::string slot = id;
        bool usable = saving || info.exists;
        buttons_.push_back({x, y, colW, 116, "", [this, &g, slot, saving, usable, en] {
            if (!usable) return;
            if (saving) {
                bool ok = g.save(slot);
                notice_ = ok ? (en ? "Saved." : "セーブしました。") : (en ? "Could not save here." : "セーブできません。");
                noticeUntil_ = g.now() + 1500;
            } else if (g.load(slot)) {
                sys_ = Sys::None;
            }
        }});
        TextLayout l = r.layoutText(text, colW - 24, 20, info.exists ? kText : kDim, 2);
        textQueue_.push_back({l, x + 12, y + 8});
    }
    if (slotPage_ > 0) button(40, 610, 200, 56, en ? "< Prev" : "＜ 前", [this] { slotPage_--; });
    if (slotPage_ < pages - 1) button(W - 240, 610, 200, 56, en ? "Next >" : "次 ＞", [this] { slotPage_++; });
    button(W / 2 - 120, 610, 240, 56, en ? "Back" : "戻る", [this, &g] { sys_ = g.waitState() == Wait::Ui ? Sys::None : Sys::Main; });
}

void Menus::drawGameScreen(Renderer& r, Game& g) {
    bool en = g.english();
    float W = r.uiW(), cx = W / 2;
    const UiRequest& ui = g.ui();
    switch (ui.kind) {
    case UiRequest::Title:
        column(r, cx, 430, 380, 62, 14, {
            {en ? "Start" : "はじめから", [&g] { g.uiDone(0); }},
            {en ? "Load" : "ロード", [this] { sys_ = Sys::Load; slotPage_ = 0; }},
            {en ? "Language: English" : "言語：日本語",
             [&g] { g.flags.setGlobal("GLanguage", g.english() ? 0 : 1); }},
            {en ? "Quit" : "終了", [this, &g] { quitRequested = true; g.uiDone(-1); }},
        });
        break;
    case UiRequest::LanguagePrompt:
        r.rect(0, 0, W, 720, kPanel);
        r.label("Language / 言語", 0, 200, W, 60, 36, kText);
        column(r, cx, 300, 380, 62, 14, {
            {"English", [&g] { g.uiDone(1); }},
            {"日本語", [&g] { g.uiDone(0); }},
        });
        break;
    case UiRequest::ChapterPreview:
        column(r, W - 230, 520, 360, 58, 12, {
            {en ? "Play" : "プレイ", [&g] { g.uiDone(1); }},
            {en ? "Back to title" : "タイトルへ", [&g] { g.uiDone(0); }},
        });
        break;
    case UiRequest::ChapterScreen: {
        r.rect(0, 0, W, 720, 0x000000A0);
        std::string head = en ? g.savePointEn : g.savePointJp;
        if (head.empty()) head = en ? "Chapter complete" : "章の終わり";
        r.label(head, 0, 170, W, 80, 44, kText);
        column(r, cx, 320, 420, 64, 16, {
            {en ? "Continue" : "次へ", [&g] { g.uiDone(0); }},
            {en ? "Tips" : "TIPS", [this, &g] { tipsPage_ = 0; g.uiDone(1); }},
        });
        break;
    }
    case UiRequest::Extras:
        r.rect(0, 0, W, 720, kPanel);
        column(r, cx, 300, 420, 64, 16, {
            {en ? "All tips" : "全てのTIPS", [this, &g] { tipsPage_ = 0; g.uiDone(1); }},
            {en ? "Back" : "戻る", [&g] { g.uiDone(-1); }},
        });
        break;
    case UiRequest::Tips: {
        r.rect(0, 0, W, 720, 0x000000D8);
        r.label(en ? "Tips" : "TIPS", 0, 20, W, 60, 40, kText);
        std::vector<int> list = visibleTips(g, ui.arg);
        const int perPage = 7;
        int pages = std::max(1, ((int)list.size() + perPage - 1) / perPage);
        tipsPage_ = std::clamp(tipsPage_, 0, pages - 1);
        float y = 95;
        for (int i = tipsPage_ * perPage; i < (int)list.size() && i < (tipsPage_ + 1) * perPage; i++) {
            int idx = list[i];
            const Tip& t = g.tips[idx];
            button(cx - 420, y, 840, 62, en ? t.title : t.titleJp, [&g, idx] { g.uiDone(idx); });
            y += 72;
        }
        if (list.empty()) r.label(en ? "No tips yet." : "TIPSはまだありません。", 0, 300, W, 60, 30, kDim);
        if (tipsPage_ > 0) button(cx - 420, 620, 200, 60, en ? "< Prev" : "＜ 前", [this] { tipsPage_--; });
        if (tipsPage_ < pages - 1) button(cx + 220, 620, 200, 60, en ? "Next >" : "次 ＞", [this] { tipsPage_++; });
        button(cx - 150, 620, 300, 60, en ? "Back" : "戻る", [&g] { g.uiDone(-1); });
        break;
    }
    case UiRequest::Select: {
        r.rect(0, 0, W, 720, 0x00000080);
        float h = 66, gap = 18, total = ui.choices.size() * (h + gap);
        float y = 360 - total / 2;
        for (size_t i = 0; i < ui.choices.size(); i++) {
            int k = (int)i;
            button(cx - 380, y, 760, h, ui.choices[i], [&g, k] { g.uiDone(k); });
            y += h + gap;
        }
        break;
    }
    case UiRequest::None: break;
    }
}

void Menus::drawSystemMenu(Renderer& r, Game& g) {
    bool en = g.english();
    float W = r.uiW(), cx = W / 2;
    r.rect(0, 0, W, 720, 0x000000C8);
    r.label(en ? "Menu" : "メニュー", 0, 30, W, 60, 40, kText);
    int speed = g.flags.getGlobal("GMessageSpeed");
    std::vector<std::pair<std::string, std::function<void()>>> left = {
        {en ? "Back to game" : "ゲームに戻る", [this] { sys_ = Sys::None; }},
        {g.canSave() ? (en ? "Save" : "セーブ") : (en ? "Save (not here)" : "セーブ（不可）"),
         [this, &g] { if (g.canSave()) { sys_ = Sys::Save; slotPage_ = 0; } }},
        {en ? "Load" : "ロード", [this] { sys_ = Sys::Load; slotPage_ = 0; }},
        {en ? "History" : "履歴", [this] { sys_ = Sys::History; historyOffset_ = 0; }},
        {g.autoMode() ? (en ? "Auto: ON" : "オート：ON") : (en ? "Auto: OFF" : "オート：OFF"),
         [this, &g] { g.setAuto(!g.autoMode()); sys_ = Sys::None; }},
        {en ? "Skip (tap to stop)" : "スキップ（タップで停止）", [this, &g] { g.setSkipping(true); sys_ = Sys::None; }},
    };
    std::vector<std::pair<std::string, std::function<void()>>> right = {
        {g.advMode() ? (en ? "Text: ADV (one line)" : "テキスト：ADV") : (en ? "Text: NVL (full screen)" : "テキスト：NVL"),
         [&g] {
             bool adv = !g.advMode();
             g.flags.setGlobal("GADVMode", adv ? 1 : 0);
             g.flags.setGlobal("GLinemodeSp", adv ? 0 : 2);
             g.text.clear();
         }},
        {en ? "Language: English" : "言語：日本語", [&g] { g.flags.setGlobal("GLanguage", g.english() ? 0 : 1); }},
        {(en ? "Text speed: " : "文字速度：") + std::to_string(speed),
         [&g, speed] { g.flags.setGlobal("GMessageSpeed", speed >= 100 ? 20 : std::min(100, speed + 20)); }},
        {en ? "Quit game" : "ゲーム終了", [this, &g] { quitRequested = true; g.quit(); }},
    };
    column(r, cx - 230, 110, 420, 62, 14, left);
    column(r, cx + 230, 110, 420, 62, 14, right);
    r.label(en ? "Tap: next line   Hold: skip   Back twice: leave the game"
               : "タップ：次へ　長押し：スキップ　戻る2回：ゲーム終了",
            0, 640, W, 40, 22, kDim);
}

void Menus::drawHistory(Renderer& r, Game& g) {
    bool en = g.english();
    float W = r.uiW();
    r.rect(0, 0, W, 720, 0x000000E0);
    const auto& h = g.text.history;
    int n = (int)h.size();
    historyOffset_ = std::clamp(historyOffset_, 0, std::max(0, n - 1));
    // Newest entry at the bottom; older entries stack upwards.
    float bottom = 690;
    for (int i = n - 1 - historyOffset_; i >= 0; i--) {
        TextLayout l = r.layoutText(en ? h[i].en : h[i].jp, W - 360, 24, kText, 2);
        float hu = r.pixelsToUi(l.height);
        if (bottom - hu < 20) break;
        bottom -= hu;
        r.drawText(l, 60, bottom);
        bottom -= 18;
    }
    if (n == 0) r.label(en ? "Nothing yet." : "まだありません。", 0, 300, W, 60, 28, kDim);
    button(W - 250, 20, 220, 56, en ? "Close" : "閉じる", [this] { sys_ = Sys::Main; });
    button(W - 250, 300, 220, 56, en ? "Older" : "前へ", [this] { historyOffset_ += 3; });
    button(W - 250, 370, 220, 56, en ? "Newer" : "次へ", [this] { historyOffset_ = std::max(0, historyOffset_ - 3); });
}

bool Menus::tap(Game& g, float ux, float uy) {
    for (auto& b : buttons_) {
        if (ux >= b.x && ux <= b.x + b.w && uy >= b.y && uy <= b.y + b.h) {
            auto act = b.action; // the action may rebuild buttons_
            act();
            return true;
        }
    }
    return active(g); // taps elsewhere on a menu do nothing
}

void Menus::back(Game& g) {
    if (sys_ == Sys::Save || sys_ == Sys::Load) { sys_ = g.waitState() == Wait::Ui ? Sys::None : Sys::Main; return; }
    if (sys_ == Sys::History) { sys_ = Sys::Main; return; }
    if (sys_ == Sys::Main) { sys_ = Sys::None; return; }
    if (g.waitState() == Wait::Ui) {
        switch (g.ui().kind) {
        case UiRequest::Tips: case UiRequest::Extras: g.uiDone(-1); return;
        case UiRequest::ChapterPreview: g.uiDone(0); return;
        default: break; // title, choices, chapter screen: open the system menu instead
        }
    }
    g.setSkipping(false);
    sys_ = Sys::Main;
}

} // namespace mg
