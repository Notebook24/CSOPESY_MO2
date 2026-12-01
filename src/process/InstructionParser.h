
#pragma once
#include <memory>
#include <string>
#include <vector>

#include "process/Instruction.h"

// Handles the instructions entered in the screen -c command
class InstructionParser {
public:
    static constexpr size_t MIN_INSTRUCTIONS = 1;
    static constexpr size_t MAX_INSTRUCTIONS = 50;

    // Parses the instructions separated by semicolons
    // If something is invalid, it returns false and stores the error message
    static bool parse(const std::string& text,
                      std::vector<std::shared_ptr<Instruction>>& out,
                      std::string& error);

    // Parses one instruction at a time
    // FOR instructions are returned as ForInstruction objects here
    static bool parseOne(const std::string& text,
                         std::shared_ptr<Instruction>& out,
                         std::string& error);
};
