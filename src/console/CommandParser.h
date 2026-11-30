#pragma once
#include <cstddef>
#include <cstdint>
#include <string>

namespace csopesy {

enum class CommandType {
    Empty,
    NotInitialized,
    Invalid,
    Initialize,
    ScreenStart,    // screen -s <name> <mem>
    ScreenCreate,   // screen -c <name> <mem> "<instructions>"
    ScreenResume,   // screen -r <name>
    ScreenList,     // screen -ls
    SchedulerStart,
    SchedulerStop,
    ReportUtil,
    ProcessSmi,
    Vmstat,
    Clear,
    Exit
};

struct ParsedCommand {
    CommandType type = CommandType::Empty;
    std::string processName;
    uint32_t memorySize = 0;
    std::string instructions;  // raw, ';'-separated, \" already turned into "
    std::string error;         // message to print when type is Invalid/NotInitialized
};

class CommandParser {
public:
    ParsedCommand parse(const std::string& line) const;

    void setInitialized(bool v) { initialized_ = v; }
    bool isInitialized() const { return initialized_; }

    // 2^6 .. 2^16 and a power of two
    static bool isValidMemorySize(uint64_t n);
    // Counts non-empty ';'-separated instructions (ignores ';' inside quotes)
    static std::size_t countInstructions(const std::string& s);

private:
    bool initialized_ = false;
};

}  // namespace csopesy