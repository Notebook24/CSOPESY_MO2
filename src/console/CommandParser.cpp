#include "console/CommandParser.h"

#include <cctype>
#include <cstdlib>
#include <sstream>
#include <vector>

namespace csopesy {

namespace {

std::string trim(const std::string& s) {
    std::size_t b = 0, e = s.size();
    while (b < e && std::isspace(static_cast<unsigned char>(s[b]))) ++b;
    while (e > b && std::isspace(static_cast<unsigned char>(s[e - 1]))) --e;
    return s.substr(b, e - b);
}

std::vector<std::string> tokenize(const std::string& s) {
    std::istringstream iss(s);
    std::vector<std::string> out;
    std::string t;
    while (iss >> t) out.push_back(t);
    return out;
}

// Digits-only parse. Returns false on empty, non-digit, or overflow.
bool parseUnsigned(const std::string& s, uint64_t& out) {
    if (s.empty() || s.size() > 10) return false;
    for (char c : s)
        if (!std::isdigit(static_cast<unsigned char>(c))) return false;
    out = std::strtoull(s.c_str(), nullptr, 10);
    return true;
}

ParsedCommand invalid(const std::string& msg) {
    ParsedCommand c;
    c.type = CommandType::Invalid;
    c.error = msg;
    return c;
}

std::string unescapeQuotes(const std::string& s) {
    std::string out;
    for (std::size_t i = 0; i < s.size(); ++i) {
        if (s[i] == '\\' && i + 1 < s.size() && s[i + 1] == '"') {
            out += '"';
            ++i;
        } else {
            out += s[i];
        }
    }
    return out;
}

}  // namespace

bool CommandParser::isValidMemorySize(uint64_t n) {
    return n >= 64 && n <= 65536 && (n & (n - 1)) == 0;
}

std::size_t CommandParser::countInstructions(const std::string& s) {
    std::size_t count = 0;
    bool inQuote = false, hasContent = false;
    for (char c : s) {
        if (c == '"') {
            inQuote = !inQuote;
            hasContent = true;
        } else if (c == ';' && !inQuote) {
            if (hasContent) ++count;
            hasContent = false;
        } else if (!std::isspace(static_cast<unsigned char>(c))) {
            hasContent = true;
        }
    }
    if (hasContent) ++count;
    return count;
}

ParsedCommand CommandParser::parse(const std::string& rawLine) const {
    ParsedCommand cmd;
    const std::string line = trim(rawLine);
    if (line.empty()) return cmd;  // Empty

    const std::vector<std::string> tok = tokenize(line);
    const std::string& name = tok[0];

    // Always available
    if (name == "initialize") { cmd.type = CommandType::Initialize; return cmd; }
    if (name == "exit")       { cmd.type = CommandType::Exit;       return cmd; }

    // Initialize gate
    if (!initialized_) {
        cmd.type = CommandType::NotInitialized;
        cmd.error = "Please run 'initialize' first.";
        return cmd;
    }

    if (name == "scheduler-start" || name == "scheduler-test") { cmd.type = CommandType::SchedulerStart; return cmd; }
    if (name == "scheduler-stop") { cmd.type = CommandType::SchedulerStop; return cmd; }
    if (name == "report-util")    { cmd.type = CommandType::ReportUtil;    return cmd; }
    if (name == "process-smi")    { cmd.type = CommandType::ProcessSmi;    return cmd; }
    if (name == "vmstat")         { cmd.type = CommandType::Vmstat;        return cmd; }
    if (name == "clear")          { cmd.type = CommandType::Clear;         return cmd; }

    if (name == "screen") {
        if (tok.size() < 2) return invalid("invalid command");
        const std::string& flag = tok[1];

        if (flag == "-ls") {
            if (tok.size() != 2) return invalid("invalid command");
            cmd.type = CommandType::ScreenList;
            return cmd;
        }

        if (flag == "-r") {
            if (tok.size() != 3) return invalid("invalid command");
            cmd.type = CommandType::ScreenResume;
            cmd.processName = tok[2];
            return cmd;
        }

        if (flag == "-s") {
            if (tok.size() != 4) return invalid("invalid command");
            uint64_t mem = 0;
            if (!parseUnsigned(tok[3], mem) || !isValidMemorySize(mem))
                return invalid("invalid memory allocation");
            cmd.type = CommandType::ScreenStart;
            cmd.processName = tok[2];
            cmd.memorySize = static_cast<uint32_t>(mem);
            return cmd;
        }

        if (flag == "-c") {
            if (tok.size() < 5) return invalid("invalid command");
            std::istringstream iss(line);
            std::string a, b, pname, sz;
            iss >> a >> b >> pname >> sz;
            std::string rest;
            std::getline(iss, rest);
            rest = trim(rest);

            uint64_t mem = 0;
            if (!parseUnsigned(sz, mem) || !isValidMemorySize(mem))
                return invalid("invalid memory allocation");
            if (rest.size() < 2 || rest.front() != '"' || rest.back() != '"')
                return invalid("invalid command");

            std::string instr = unescapeQuotes(rest.substr(1, rest.size() - 2));
            std::size_t n = countInstructions(instr);
            if (n < 1 || n > 50) return invalid("invalid command");

            cmd.type = CommandType::ScreenCreate;
            cmd.processName = pname;
            cmd.memorySize = static_cast<uint32_t>(mem);
            cmd.instructions = instr;
            return cmd;
        }

        return invalid("invalid command");
    }

    return invalid("Unknown command: " + name);
}

}  // namespace csopesy