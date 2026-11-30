
#include "process/Instruction.h"
#include "process/Process.h"

#include <algorithm>
#include <cstdint>
#include <string>
#include <utility>

// Gets the value of either a literal or a variable
bool Instruction::readOperand(
    Process& proc,
    MemoryManager& mem,
    const Operand& op,
    uint16_t& out
) {
    // If it's a number we don't need to access memory
    if (!op.isVar) {
        out = op.literal;
        return true;
    }

    // Find the variable's slot in the symbol table
    int slot = proc.symbols().find(op.name);

    // An undeclared variable is treated as 0
    if (slot == -1) {
        out = 0;
        return true;
    }

    uint32_t address = SymbolTable::addressOf(slot);

    // Read the variable's value through MemoryManager
    AccessResult result = mem.read(proc.pid(), address);

    if (!result.ok) {
        proc.flagViolation(result.badAddress);
        return false;
    }

    out = result.value;
    return true;
}

// Stores a value in a variable
bool Instruction::writeVar(
    Process& proc,
    MemoryManager& mem,
    const std::string& name,
    uint16_t value
) {
    // Check whether the variable already exists
    int slot = proc.symbols().find(name);

    // Declare it if it doesn't exist yet
    if (slot == -1) {
        slot = proc.symbols().declare(name);
    }

    // If the symbol table is full, skip the write
    if (slot == -1) {
        return true;
    }

    uint32_t address = SymbolTable::addressOf(slot);

    AccessResult result = mem.write(proc.pid(), address, value);

    if (!result.ok) {
        proc.flagViolation(result.badAddress);
        return false;
    }

    return true;
}

// PRINT
ExecResult PrintInstruction::execute(Process& proc, MemoryManager& mem) {
    std::string output = text_;

    if (hasVar_) {
        uint16_t value = 0;

        if (!readOperand(proc, mem, var_, value)) {
            return ExecResult::Violation;
        }

        output += std::to_string(value);
    }

    proc.addLog(output);
    return ExecResult::Done;
}

std::string PrintInstruction::toString() const {
    return "PRINT(\"" + text_ + "\")";
}

// DECLARE
ExecResult DeclareInstruction::execute(Process& proc, MemoryManager& mem) {
    if (!writeVar(proc, mem, name_, value_)) {
        return ExecResult::Violation;
    }

    return ExecResult::Done;
}

std::string DeclareInstruction::toString() const {
    return "DECLARE " + name_ + " " + std::to_string(value_);
}

// ADD
ExecResult AddInstruction::execute(Process& proc, MemoryManager& mem) {
    uint16_t a = 0;
    uint16_t b = 0;

    if (!readOperand(proc, mem, a_, a)) {
        return ExecResult::Violation;
    }

    if (!readOperand(proc, mem, b_, b)) {
        return ExecResult::Violation;
    }

    // Use a wider type to prevent overflow during addition.
    uint32_t sum = static_cast<uint32_t>(a) + b;

    // Clamp the result to the maximum uint16_t value.
    uint16_t result = static_cast<uint16_t>(
        std::min(sum, static_cast<uint32_t>(65535))
    );

    if (!writeVar(proc, mem, dest_, result)) {
        return ExecResult::Violation;
    }

    return ExecResult::Done;
}

std::string AddInstruction::toString() const {
    return "ADD " + dest_;
}

// SUBTRACT
ExecResult SubtractInstruction::execute(Process& proc, MemoryManager& mem) {
    uint16_t a = 0;
    uint16_t b = 0;

    if (!readOperand(proc, mem, a_, a)) {
        return ExecResult::Violation;
    }

    if (!readOperand(proc, mem, b_, b)) {
        return ExecResult::Violation;
    }

    // Prevent the result from becoming negative.
    uint16_t result = (a >= b) ? (a - b) : 0;

    if (!writeVar(proc, mem, dest_, result)) {
        return ExecResult::Violation;
    }

    return ExecResult::Done;
}

std::string SubtractInstruction::toString() const {
    return "SUBTRACT " + dest_;
}

// SLEEP
ExecResult SleepInstruction::execute(Process& proc, MemoryManager&) {
    proc.setSleep(ticks_);
    return ExecResult::Sleep;
}

std::string SleepInstruction::toString() const {
    return "SLEEP " + std::to_string(ticks_);
}

// READ
ExecResult ReadInstruction::execute(Process& proc, MemoryManager& mem) {
    // Read the value from the specified memory address.
    AccessResult result = mem.read(proc.pid(), address_);

    if (!result.ok) {
        proc.flagViolation(result.badAddress);
        return ExecResult::Violation;
    }

    // Store the retrieved value in the destination variable.
    if (!writeVar(proc, mem, var_, result.value)) {
        return ExecResult::Violation;
    }

    return ExecResult::Done;
}

std::string ReadInstruction::toString() const {
    return "READ " + var_;
}

// WRITE
ExecResult WriteInstruction::execute(Process& proc, MemoryManager& mem) {
    uint16_t value = 0;

    // Resolve the value first. It can be a literal or a variable.
    if (!readOperand(proc, mem, value_, value)) {
        return ExecResult::Violation;
    }

    // Write the value to the specified memory address.
    AccessResult result = mem.write(proc.pid(), address_, value);

    if (!result.ok) {
        proc.flagViolation(result.badAddress);
        return ExecResult::Violation;
    }

    return ExecResult::Done;
}

std::string WriteInstruction::toString() const {
    return "WRITE";
}

// FOR
std::string ForInstruction::toString() const {
    return "FOR " + std::to_string(repeats_);
}

void ForInstruction::appendExpanded(
    std::vector<std::shared_ptr<Instruction>>& out
) const {
    for (uint32_t i = 0; i < repeats_; i++) {
        for (const auto& instruction : body_) {
            if (!instruction) {
                continue;
            }

            // If this instruction is another FOR, expand it too.
            std::shared_ptr<ForInstruction> nested =
                std::dynamic_pointer_cast<ForInstruction>(instruction);

            if (nested) {
                nested->appendExpanded(out);
            } else {
                out.push_back(instruction);
            }
        }
    }
}
