#pragma once
#include <cstdint>
#include <string>

namespace HexUtil {
// Parses "0x500" / "0X1F" into out. Returns false if the text is not a 0x-prefixed
// hex literal or does not fit in 32 bits (callers should treat that as an invalid address).
bool parseHex(const std::string& text, uint32_t& out);

// Formats a value as "0x500" (uppercase digits, no padding).
std::string toHex(uint32_t value);
}  // namespace HexUtil
