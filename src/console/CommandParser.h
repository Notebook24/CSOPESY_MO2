#pragma once
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

// One line typed by the user, split into whitespace-separated tokens.
struct ParsedCommand {
    std::string raw;                 // the trimmed line as typed
    std::vector<std::string> tokens; // whitespace-split words
    std::string name;                // first token, lower-cased ("" if the line is empty)

    bool empty() const { return tokens.empty(); }
};

class CommandParser {
public:
    static ParsedCommand parse(const std::string& line);

    static std::string trim(const std::string& s);

    // Digits only, fits in 32 bits.
    static bool parseUInt(const std::string& text, uint32_t& out);

    // Everything after the first n whitespace-separated tokens, trimmed.
    // Used by "screen -c" so the quoted instruction string stays in one piece.
    static std::string restAfterTokens(const std::string& line, size_t n);

    // "abc" -> abc. Returns false if text is not wrapped in double quotes.
    // Escaped quotes (\") inside are left untouched; InstructionParser unescapes them.
    static bool extractQuoted(const std::string& text, std::string& out);
};