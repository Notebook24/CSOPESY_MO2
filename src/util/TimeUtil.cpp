#include "util/TimeUtil.h"

#include <ctime>

namespace {
std::tm localTm() {
    std::time_t t = std::time(nullptr);
    std::tm tmv{};
#ifdef _WIN32
    localtime_s(&tmv, &t);
#else
    localtime_r(&t, &tmv);
#endif
    return tmv;
}
std::string fmt(const char* f) {
    std::tm tmv = localTm();
    char buf[64];
    std::strftime(buf, sizeof(buf), f, &tmv);
    return buf;
}
}  // namespace

namespace TimeUtil {
std::string nowHMS() { return fmt("%H:%M:%S"); }
std::string nowTimestamp() { return fmt("%m/%d/%Y, %I:%M:%S %p"); }
}  // namespace TimeUtil
