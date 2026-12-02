#include "text.h"

#include <algorithm>

namespace mg {

static bool isContinuationByte(unsigned char c) { return (c & 0xC0) == 0x80; }

int visibleLength(const std::string& s) {
    int n = 0;
    for (size_t i = 0; i < s.size();) {
        if (s[i] == '<') {
            size_t e = s.find('>', i);
            if (e != std::string::npos) { i = e + 1; continue; }
        }
        i++;
        while (i < s.size() && isContinuationByte((unsigned char)s[i])) i++;
        n++;
    }
    return n;
}

size_t visiblePrefix(const std::string& s, int n) {
    size_t i = 0;
    int seen = 0;
    while (i < s.size()) {
        if (s[i] == '<') {
            size_t e = s.find('>', i);
            if (e != std::string::npos) { i = e + 1; continue; }
        }
        if (seen >= n) break;
        i++;
        while (i < s.size() && isContinuationByte((unsigned char)s[i])) i++;
        seen++;
    }
    return i;
}

std::string stripTags(const std::string& s) {
    std::string out;
    for (size_t i = 0; i < s.size(); i++) {
        if (s[i] == '<') {
            size_t e = s.find('>', i);
            if (e != std::string::npos) { i = e; continue; }
        }
        out += s[i];
    }
    return out;
}

static std::string applyNameFormat(const std::string& format, const std::string& name) {
    if (name.empty()) return "";
    std::string out = format;
    size_t p = out.find("{0}");
    if (p == std::string::npos) return name + "\n";
    out.replace(p, 3, name);
    // The format string from the scripts contains a literal backslash-n.
    for (size_t q; (q = out.find("\\n")) != std::string::npos;) out.replace(q, 2, "\n");
    return out;
}

static std::string unescape(std::string s) {
    for (size_t q; (q = s.find("\\n")) != std::string::npos;) s.replace(q, 2, "\n");
    return s;
}

void TextBox::add(const std::string& nameJp, const std::string& textJp, const std::string& nameEn,
                  const std::string& textEn, int mode, bool english, int speed, double now) {
    std::string addJp = applyNameFormat(nameFormat, nameJp) + unescape(textJp);
    std::string addEn = applyNameFormat(nameFormat, nameEn) + unescape(textEn);
    // English lines appended after a sentence end get a separating space.
    if (!en.empty() && !addEn.empty() && en.back() != '\n' && en.back() != ' ') {
        char last = en.back();
        if (last == '.' || last == ',' || last == '!' || last == '?' || last == '"') addEn = " " + addEn;
    }
    typedFrom_[0] = visibleLength(jp);
    typedFrom_[1] = visibleLength(en);
    jp += addJp;
    en += addEn;
    pendingJp_ += addJp;
    pendingEn_ += addEn;
    mode_ = mode;

    // Per character: 0.025s * (100 - speed)/100 * 2, doubled for Japanese.
    int chars = visibleLength(english ? addEn : addJp);
    double perChar = 0.025 * (100 - std::clamp(speed, 0, 100)) / 100.0 * 2.0 * 1000.0;
    if (!english) perChar *= 2;
    typeStart_ = now;
    typeEnd_ = now + chars * perChar;
    if (mode == LineNormal || mode == LineWaitForInput) pushHistory();
}

void TextBox::pushHistory() {
    std::string j = stripTags(pendingJp_), e = stripTags(pendingEn_);
    if (!j.empty() || !e.empty()) history.push_back({j, e});
    if (history.size() > 300) history.erase(history.begin(), history.begin() + 50);
    pendingJp_.clear();
    pendingEn_.clear();
}

void TextBox::clear() {
    if (!pendingJp_.empty() || !pendingEn_.empty()) pushHistory();
    jp.clear();
    en.clear();
    typedFrom_[0] = typedFrom_[1] = 0;
    typeEnd_ = 0;
}

int TextBox::visibleChars(bool english, double now) const {
    int total = visibleLength(english ? en : jp);
    if (now >= typeEnd_ || typeEnd_ <= typeStart_) return total;
    int from = typedFrom_[english ? 1 : 0];
    double f = (now - typeStart_) / (typeEnd_ - typeStart_);
    return std::min(total, from + (int)((total - from) * f));
}

void TextBox::setTypeStartForRestore(bool) {
    typedFrom_[0] = visibleLength(jp);
    typedFrom_[1] = visibleLength(en);
    typeEnd_ = 0;
}

} // namespace mg
