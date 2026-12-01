
#include "process/InstructionParser.h"

#include <algorithm>
#include <cctype>
#include <sstream>

#include "util/HexUtil.h"

namespace {

const size_t MAX_FOR_REPEATS = 1000000;  // Limit how many times a FOR can repeat

// Removes extra spaces at the beginning and end
std::string trim(const std::string& s) {
    size_t b = 0, e = s.size();
    while (b < e && std::isspace(static_cast<unsigned char>(s[b]))) ++b;
    while (e > b && std::isspace(static_cast<unsigned char>(s[e - 1]))) --e;
    return s.substr(b, e - b);
}

// Changes the instruction name to uppercase
std::string toUpper(std::string s) {
    for (auto& c : s) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
    return s;
}

// Checks if the input only contains digits
bool isNumber(const std::string& s) {
    if (s.empty()) return false;
    for (char c : s)
        if (!std::isdigit(static_cast<unsigned char>(c))) 
            return false;
    return true;
}

// Checks if a variable name is valid
bool isIdent(const std::string& s) {
    if (s.empty()) return false;
    if (std::isdigit(static_cast<unsigned char>(s[0]))) return false;
    for (char c : s)
        if (!std::isalnum(static_cast<unsigned char>(c)) && c != '_') 
            return false;
    return true;
}

// Converts a number while keeping it within the allowed limit
unsigned long long clampNumber(const std::string& digits, unsigned long long cap) {
    unsigned long long v = 0;
    for (char c : digits) {
        v = v * 10 + static_cast<unsigned>(c - '0');
        if (v > cap) return cap;
    }
    return v;
}

// Checks whether the input is a number or a variable
bool toOperand(const std::string& tok, Operand& out) {
    if (isNumber(tok)) {
        out = Operand::lit(static_cast<uint16_t>(clampNumber(tok, 65535)));
        return true;
    }
    if (isIdent(tok)) {
        out = Operand::var(tok);
        return true;
    }
    return false;
}

// Splits the instruction into separate words
std::vector<std::string> splitWhitespace(const std::string& s) {
    std::istringstream ss(s);
    std::vector<std::string> out;
    std::string t;
    while (ss >> t) out.push_back(t);
    return out;
}

// Splits the input without separating anything inside quotes or brackets
std::vector<std::string> splitTop(const std::string& s, char sep) {
    std::vector<std::string> parts;
    std::string cur;
    bool inQuote = false;
    int depth = 0;
    for (char c : s) {
        if (c == '"') inQuote = !inQuote;
        if (!inQuote) {
            if (c == '(' || c == '[') ++depth;
            else if (c == ')' || c == ']') --depth;
        }
        if (c == sep && !inQuote && depth == 0) {
            parts.push_back(cur);
            cur.clear();
        } else {
            cur += c;
        }
    }
    parts.push_back(cur);
    return parts;
}

// Handles escaped quotation marks in the input
std::string unescapeQuotes(const std::string& s) {
    std::string out;
    for (size_t i = 0; i < s.size(); ++i) {
        if (s[i] == '\\' && i + 1 < s.size() && s[i + 1] == '"') {
            out += '"';
            ++i;
        } else {
            out += s[i];
        }
    }
    return out;
}

// Separates instructions using semicolons
bool splitStatements(const std::string& text, std::vector<std::string>& stmts, std::string& error) {
    stmts = splitTop(text, ';');
    for (auto& s : stmts) s = trim(s);

    // Allow one semicolon at the end
    if (stmts.size() > 1 && stmts.back().empty()) stmts.pop_back();

    for (const auto& s : stmts) {
        if (s.empty()) {
            error = "empty instruction";
            return false;
        }
    }
    return true;
}

bool parseStatementList(const std::string& text,
                        std::vector<std::shared_ptr<Instruction>>& out, std::string& error);

// Reads the text and optional variable from a PRINT instruction
bool parsePrint(const std::string& stmt, std::shared_ptr<Instruction>& out, std::string& error) {
    std::string rest = trim(stmt.substr(5));
    if (rest.size() < 2 || rest.front() != '(' || rest.back() != ')') {
        error = "PRINT needs parentheses";
        return false;
    }
    std::string inner = trim(rest.substr(1, rest.size() - 2));
    if (inner.empty() || inner[0] != '"') {
        error = "PRINT text must start with a quote";
        return false;
    }
    size_t q = inner.find('"', 1);
    if (q == std::string::npos) {
        error = "PRINT is missing the closing quote";
        return false;
    }
    std::string text = inner.substr(1, q - 1);
    std::string after = trim(inner.substr(q + 1));

    if (after.empty()) {
        out = std::make_shared<PrintInstruction>(text, false, Operand());
        return true;
    }
    if (after[0] != '+') {
        error = "expected + after the PRINT text";
        return false;
    }
    Operand op;
    if (!toOperand(trim(after.substr(1)), op)) {
        error = "bad PRINT variable";
        return false;
    }
    out = std::make_shared<PrintInstruction>(text, true, op);
    return true;
}

// Reads the instructions inside a FOR and its repeat count
bool parseFor(const std::string& stmt, std::shared_ptr<Instruction>& out, std::string& error) {
    std::string rest = trim(stmt.substr(3));
    if (rest.size() < 2 || rest.front() != '(' || rest.back() != ')') {
        error = "FOR needs parentheses";
        return false;
    }
    std::string inner = trim(rest.substr(1, rest.size() - 2));
    if (inner.empty() || inner[0] != '[') {
        error = "FOR body must be in [ ]";
        return false;
    }

    // Find the closing bracket for the FOR body
    int depth = 0;
    bool inQuote = false;
    size_t close = std::string::npos;
    for (size_t i = 0; i < inner.size(); ++i) {
        char c = inner[i];
        if (c == '"') inQuote = !inQuote;
        if (inQuote) continue;
        if (c == '[') ++depth;
        else if (c == ']' && --depth == 0) { close = i; break; }
    }
    if (close == std::string::npos) {
        error = "FOR is missing the closing ]";
        return false;
    }

    std::string bodyText = inner.substr(1, close - 1);
    std::string after = trim(inner.substr(close + 1));
    if (after.empty() || after[0] != ',') {
        error = "FOR needs , repeats after the body";
        return false;
    }
    std::string repeatsText = trim(after.substr(1));
    if (!isNumber(repeatsText)) {
        error = "FOR repeats must be a number";
        return false;
    }
    unsigned long long repeats = clampNumber(repeatsText, MAX_FOR_REPEATS + 1);
    if (repeats == 0 || repeats > MAX_FOR_REPEATS) {
        error = "FOR repeats out of range";
        return false;
    }

    std::vector<std::shared_ptr<Instruction>> body;
    if (!parseStatementList(bodyText, body, error)) return false;
    if (body.empty()) {
        error = "FOR body is empty";
        return false;
    }
    out = std::make_shared<ForInstruction>(body, static_cast<uint32_t>(repeats));
    return true;
}

// Parses the instructions inside a FOR without expanding them yet
bool parseStatementList(const std::string& text,
                        std::vector<std::shared_ptr<Instruction>>& out, std::string& error) {
    std::vector<std::string> stmts;
    if (!splitStatements(text, stmts, error)) return false;
    for (const auto& s : stmts) {
        std::shared_ptr<Instruction> ins;
        if (!InstructionParser::parseOne(s, ins, error)) return false;
        out.push_back(ins);
    }
    return true;
}

}  // namespace

bool InstructionParser::parseOne(const std::string& text, std::shared_ptr<Instruction>& out,
                                 std::string& error) {
    std::string stmt = trim(text);
    if (stmt.empty()) {
        error = "empty instruction";
        return false;
    }

    // Get the instruction name
    size_t end = stmt.find_first_of(" \t(");
    std::string keyword = toUpper(stmt.substr(0, end));

    if (keyword == "PRINT") return parsePrint(stmt, out, error);
    if (keyword == "FOR") return parseFor(stmt, out, error);

    std::vector<std::string> t = splitWhitespace(stmt);

    if (keyword == "DECLARE") { // DECLARE var value
        if (t.size() != 3 || !isIdent(t[1]) || !isNumber(t[2])) {
            error = "usage: DECLARE var value";
            return false;
        }
        out = std::make_shared<DeclareInstruction>(
            t[1], static_cast<uint16_t>(clampNumber(t[2], 65535)));
        return true;
    }

    if (keyword == "ADD" || keyword == "SUBTRACT") { // ADD dest a b
        Operand a, b;
        if (t.size() != 4 || !isIdent(t[1]) || !toOperand(t[2], a) || !toOperand(t[3], b)) {
            error = "usage: " + keyword + " dest a b";
            return false;
        }
        if (keyword == "ADD") out = std::make_shared<AddInstruction>(t[1], a, b);
        else out = std::make_shared<SubtractInstruction>(t[1], a, b);
        return true;
    }

    if (keyword == "SLEEP") { // SLEEP n
        if (t.size() != 2 || !isNumber(t[1])) {
            error = "usage: SLEEP ticks";
            return false;
        }
        out = std::make_shared<SleepInstruction>(static_cast<uint8_t>(clampNumber(t[1], 255)));
        return true;
    }

    if (keyword == "READ") { // READ var 0xADDR
        uint32_t addr = 0;
        if (t.size() != 3 || !isIdent(t[1]) || !HexUtil::parseHex(t[2], addr)) {
            error = "usage: READ var 0xADDRESS";
            return false;
        }
        out = std::make_shared<ReadInstruction>(t[1], addr);
        return true;
    }

    if (keyword == "WRITE") { // WRITE 0xADDR value
        uint32_t addr = 0;
        Operand v;
        if (t.size() != 3 || !HexUtil::parseHex(t[1], addr) || !toOperand(t[2], v)) {
            error = "usage: WRITE 0xADDRESS value";
            return false;
        }
        out = std::make_shared<WriteInstruction>(addr, v);
        return true;
    }

    error = "unknown instruction: " + keyword;
    return false;
}

bool InstructionParser::parse(const std::string& text,
                              std::vector<std::shared_ptr<Instruction>>& out,
                              std::string& error) {
    out.clear();
    std::vector<std::string> stmts;
    if (!splitStatements(unescapeQuotes(text), stmts, error)) return false;

    // Check the number of instructions entered
    if (stmts.size() < MIN_INSTRUCTIONS || stmts.size() > MAX_INSTRUCTIONS) {
        error = "need 1 to 50 instructions";
        return false;
    }

    for (const auto& s : stmts) {
        std::shared_ptr<Instruction> ins;
        if (!parseOne(s, ins, error)) {
            out.clear();
            return false;
        }
        if (ins->type() == InstructionType::FOR) {
            static_cast<const ForInstruction*>(ins.get())->appendExpanded(out);
        } else {
            out.push_back(ins);
        }
    }
    return true;
}
