// Host builds (tests, desktop): log to stderr. MG_QUIET=1 hides info lines.
#include <cstdio>
#include <cstdlib>

#include "util.h"

namespace mg {
void logLine(int level, const std::string& msg) {
    static const bool quiet = std::getenv("MG_QUIET") != nullptr;
    if (quiet && level == 0) return;
    static const char* tags[] = {"info", "warn", "error"};
    std::fprintf(stderr, "[mg %s] %s\n", tags[level < 0 || level > 2 ? 2 : level], msg.c_str());
}
} // namespace mg
