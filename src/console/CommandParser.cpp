#include "console/CommandParser.h"

#include <cctype>
#include <sstream>

std::string CommandParser::trim(const std::string& s) {
    size_t b = 0, e = s.size();
    while (b < e && std::isspace(static_cast<unsigned char>(s[b]))) ++b;
    while (e > b && std::isspace(static_cast<unsigned char>(s[e - 1]))) --e;
    return s.substr(b, e - b);
}

ParsedCommand CommandParser::parse(const std::string& line) {
    ParsedCommand cmd;
    cmd.raw = trim(line);

    std::istringstream ss(cmd.raw);
    std::string tok;
    while (ss >> tok) cmd.tokens.push_back(tok);

    if (!cmd.tokens.empty()) {
        cmd.name = cmd.tokens[0];
        for (auto& c : cmd.name) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    }
    return cmd;
}

bool CommandParser::parseUInt(const std::string& text, uint32_t& out) {
    if (text.empty() || text.size() > 10) return false;
    for (char c : text)
        if (!std::isdigit(static_cast<unsigned char>(c))) return false;
    unsigned long long v = std::stoull(text);
    if (v > 0xFFFFFFFFULL) return false;
    out = static_cast<uint32_t>(v);
    return true;
}

std::string CommandParser::restAfterTokens(const std::string& line, size_t n) {
    size_t i = 0;
    const size_t len = line.size();
    for (size_t found = 0; found < n; ++found) {
        while (i < len && std::isspace(static_cast<unsigned char>(line[i]))) ++i;
        if (i >= len) return "";
        while (i < len && !std::isspace(static_cast<unsigned char>(line[i]))) ++i;
    }
    return trim(line.substr(i));
}

bool CommandParser::extractQuoted(const std::string& text, std::string& out) {
    std::string t = trim(text);
    if (t.size() < 2 || t.front() != '"' || t.back() != '"') return false;
    out = t.substr(1, t.size() - 2);
    return true;
}