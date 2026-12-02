// Message window text: what OutputLine has accumulated in each language, and typing progress.
#pragma once
#include <string>
#include <vector>

namespace mg {

enum LineMode { LineNormal = 0, LineContinue = 1, LineWaitForInput = 2, LineContinueAfterTyping = 3 };

struct HistoryEntry {
    std::string jp, en;
};

// Counts the characters a reader sees (UTF-8 code points, rich-text tags excluded).
int visibleLength(const std::string& s);
// Byte offset in `s` after `n` visible characters (tags before that point are included).
size_t visiblePrefix(const std::string& s, int n);
// Removes <tags>.
std::string stripTags(const std::string& s);

class TextBox {
public:
    std::string jp, en;           // full text currently in the window, with rich-text tags
    std::vector<HistoryEntry> history;
    std::string nameFormat = "{0}"; // 07th-Mod ADV: "<size=+4>{0}\n</size>"

    // Adds a line. `speed` is the 0..100 message speed (100 = instant).
    void add(const std::string& nameJp, const std::string& textJp, const std::string& nameEn,
             const std::string& textEn, int mode, bool english, int speed, double now);
    void clear();
    bool typing(double now) const { return now < typeEnd_; }
    void finishTyping() { typeEnd_ = 0; }
    // Characters of the current language visible at `now` (for the typewriter effect).
    int visibleChars(bool english, double now) const;
    int lastMode() const { return mode_; }
    void setTypeStartForRestore(bool english);

private:
    void pushHistory();
    int mode_ = LineNormal;
    int typedFrom_[2] = {0, 0}; // visible chars already shown before the current line [jp, en]
    double typeStart_ = 0, typeEnd_ = 0;
    std::string pendingJp_, pendingEn_;
};

} // namespace mg
