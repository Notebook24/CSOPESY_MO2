#pragma once
#include <string>

namespace TimeUtil {
// "14:05:09" - used in the memory access violation message.
std::string nowHMS();
// "11/29/2026, 02:05:09 PM" - same style as the MO1 screen/process logs.
std::string nowTimestamp();
}  // namespace TimeUtil
