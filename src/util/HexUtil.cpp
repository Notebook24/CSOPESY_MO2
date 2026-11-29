#include "util/HexUtil.h"

#include <cctype>
#include <sstream>

namespace HexUtil {

bool parseHex(const std::string& text, uint32_t& out) {
    size_t b = 0, e = text.size();
    while (b < e && std::isspace(static_cast<unsigned char>(text[b]))) ++b;
    while (e > b && std::isspace(static_cast<unsigned char>(text[e - 1]))) --e;
    if (e - b < 3) return false;
    if (text[b] != '0' || (text[b + 1] != 'x' && text[b + 1] != 'X')) return false;

    uint64_t value = 0;
    for (size_t i = b + 2; i < e; ++i) {
        char c = text[i];
        int d;
        if (c >= '0' && c <= '9') d = c - '0';
        else if (c >= 'a' && c <= 'f') d = c - 'a' + 10;
        else if (c >= 'A' && c <= 'F') d = c - 'A' + 10;
        else return false;
        value = value * 16 + static_cast<uint64_t>(d);
        if (value > 0xFFFFFFFFULL) return false;
    }
    out = static_cast<uint32_t>(value);
    return true;
}

std::string toHex(uint32_t value) {
    std::ostringstream ss;
    ss << "0x" << std::uppercase << std::hex << value;
    return ss.str();
}

}  // namespace HexUtil
