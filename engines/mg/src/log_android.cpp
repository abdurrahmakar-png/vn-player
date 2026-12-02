// Android: log to logcat under the tag "Higurashi" (VN Player's error log collects it).
#include <android/log.h>

#include "util.h"

namespace mg {
void logLine(int level, const std::string& msg) {
    int prio = level == 0 ? ANDROID_LOG_INFO : level == 1 ? ANDROID_LOG_WARN : ANDROID_LOG_ERROR;
    __android_log_write(prio, "Higurashi", msg.c_str());
}
} // namespace mg
