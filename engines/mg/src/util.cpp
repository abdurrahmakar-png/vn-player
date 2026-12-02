#include "util.h"

#include <cctype>
#include <vector>

namespace mg {

std::string fmt(const char* f, ...) {
    va_list ap;
    va_start(ap, f);
    va_list ap2;
    va_copy(ap2, ap);
    int n = std::vsnprintf(nullptr, 0, f, ap);
    va_end(ap);
    std::vector<char> buf(n > 0 ? n + 1 : 1);
    std::vsnprintf(buf.data(), buf.size(), f, ap2);
    va_end(ap2);
    return std::string(buf.data());
}

std::string lower(std::string s) {
    for (auto& c : s) c = (char)std::tolower((unsigned char)c);
    return s;
}

float ease(int type, float t) {
    t = std::clamp(t, 0.0f, 1.0f);
    const float pi = 3.14159265f;
    switch (type) {
    case 1: return t * t;                                  // ease in (quad)
    case 2: return 1 - (1 - t) * (1 - t);                  // ease out (quad)
    case 3: return t < 0.5f ? 2 * t * t : 1 - std::pow(-2 * t + 2, 2.0f) / 2; // in-out
    case 4: return t * t * t;
    case 5: return 1 - std::pow(1 - t, 3.0f);
    case 6: return t < 0.5f ? 4 * t * t * t : 1 - std::pow(-2 * t + 2, 3.0f) / 2;
    case 7: return 1 - std::cos(t * pi / 2);               // sine in
    case 8: return std::sin(t * pi / 2);                   // sine out
    case 9: return -(std::cos(pi * t) - 1) / 2;            // sine in-out
    default: return t;
    }
}

} // namespace mg
