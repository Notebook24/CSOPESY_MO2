
#include "process/Instruction.h"

#include <algorithm>

#include "process/Process.h"
#include "util/HexUtil.h"

namespace {
// Converts the operand to a string for toString()
std::string opStr(const Operand& o) {
    return o.isVar ? o.name : std::to_string(o.literal);
}
}  // namespace

// Helper functions for reading and writing values
bool Instruction::readOperand(Process& proc, MemoryManager& mem, const Operand& op, uint16_t& out) {
    if (!op.isVar) {            // If it's just a number, use it directly
        out = op.literal;
        return true;
    }

    int slot = proc.symbols().find(op.name);
    if (slot < 0) {             // If the variable hasn't been declared, treat it as 0
        out = 0;
        return true;
    }

    // Get the variable's value from memory
    AccessResult r = mem.read(proc.pid(), SymbolTable::addressOf(slot));
    if (!r.ok) {
        proc.flagViolation(r.badAddress);
        return false;
    }
    out = r.value;
    return true;
}

bool Instruction::writeVar(Process& proc, MemoryManager& mem, const std::string& name, uint16_t value) {
    int slot = proc.symbols().declare(name);
    if (slot < 0) return true;  // Ignore it if there are no more available slots

    // Save the variable's value in memory
    AccessResult r = mem.write(proc.pid(), SymbolTable::addressOf(slot), value);
    if (!r.ok) {
        proc.flagViolation(r.badAddress);
        return false;
    }
    return true;
}

// PRINT
ExecResult PrintInstruction::execute(Process& proc, MemoryManager& mem) {
    std::string msg = text_;
    if (hasVar_) {
        uint16_t v = 0;
        if (!readOperand(proc, mem, var_, v)) return ExecResult::Violation;
        msg += std::to_string(v);
    }
    proc.addLog(msg);
    return ExecResult::Done;
}

std::string PrintInstruction::toString() const {
    std::string s = "PRINT(\"" + text_ + "\"";
    if (hasVar_) s += " + " + opStr(var_);
    return s + ")";
}

// DECLARE
ExecResult DeclareInstruction::execute(Process& proc, MemoryManager& mem) {
    if (!writeVar(proc, mem, name_, value_)) return ExecResult::Violation;
    return ExecResult::Done;
}

std::string DeclareInstruction::toString() const {
    return "DECLARE " + name_ + " " + std::to_string(value_);
}

// ADD / SUBTRACT
ExecResult AddInstruction::execute(Process& proc, MemoryManager& mem) {
    uint16_t a = 0, b = 0;
    if (!readOperand(proc, mem, a_, a)) return ExecResult::Violation;
    if (!readOperand(proc, mem, b_, b)) return ExecResult::Violation;

    uint32_t sum = static_cast<uint32_t>(a) + b;     // Use 32 bits so the result doesn't overflow
    uint16_t result = static_cast<uint16_t>(std::min<uint32_t>(sum, 65535));

    if (!writeVar(proc, mem, dest_, result)) return ExecResult::Violation;
    return ExecResult::Done;
}

std::string AddInstruction::toString() const {
    return "ADD " + dest_ + " " + opStr(a_) + " " + opStr(b_);
}

ExecResult SubtractInstruction::execute(Process& proc, MemoryManager& mem) {
    uint16_t a = 0, b = 0;
    if (!readOperand(proc, mem, a_, a)) return ExecResult::Violation;
    if (!readOperand(proc, mem, b_, b)) return ExecResult::Violation;

    uint16_t result = (a > b) ? static_cast<uint16_t>(a - b) : 0;  // Make sure the result doesn't go below 0

    if (!writeVar(proc, mem, dest_, result)) return ExecResult::Violation;
    return ExecResult::Done;
}

std::string SubtractInstruction::toString() const {
    return "SUBTRACT " + dest_ + " " + opStr(a_) + " " + opStr(b_);
}

// SLEEP
ExecResult SleepInstruction::execute(Process& proc, MemoryManager&) {
    proc.setSleep(ticks_);   // Set how many ticks the process needs to sleep
    return ExecResult::Sleep;
}

std::string SleepInstruction::toString() const {
    return "SLEEP " + std::to_string(static_cast<int>(ticks_));
}

// READ / WRITE
ExecResult ReadInstruction::execute(Process& proc, MemoryManager& mem) {
    // Get the value stored at the given memory address
    AccessResult r = mem.read(proc.pid(), address_);
    if (!r.ok) {
        proc.flagViolation(r.badAddress);
        return ExecResult::Violation;
    }

    // Store the value we got in the variable
    if (!writeVar(proc, mem, var_, r.value)) return ExecResult::Violation;
    return ExecResult::Done;
}

std::string ReadInstruction::toString() const {
    return "READ " + var_ + " " + HexUtil::toHex(address_);
}

ExecResult WriteInstruction::execute(Process& proc, MemoryManager& mem) {
    uint16_t v = 0;
    if (!readOperand(proc, mem, value_, v)) return ExecResult::Violation;

    // Write the value to the given memory address
    AccessResult r = mem.write(proc.pid(), address_, v);
    if (!r.ok) {
        proc.flagViolation(r.badAddress);
        return ExecResult::Violation;
    }
    return ExecResult::Done;
}

std::string WriteInstruction::toString() const {
    return "WRITE " + HexUtil::toHex(address_) + " " + opStr(value_);
}

// FOR
std::string ForInstruction::toString() const {
    std::string s = "FOR([";
    for (size_t i = 0; i < body_.size(); ++i) {
        if (i) s += "; ";
        s += body_[i]->toString();
    }
    return s + "], " + std::to_string(repeats_) + ")";
}

void ForInstruction::appendExpanded(std::vector<std::shared_ptr<Instruction>>& out) const {
    for (uint32_t i = 0; i < repeats_; ++i) {
        for (const auto& ins : body_) {
            if (ins->type() == InstructionType::FOR) {
                // Expand the FOR inside this one too
                static_cast<const ForInstruction*>(ins.get())->appendExpanded(out);
            } else {
                out.push_back(ins);   // Add the instruction to the list
            }
        }
    }
}
