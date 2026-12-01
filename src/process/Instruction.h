#pragma once
#include <cstdint>
#include <memory>
#include <string>
#include <vector>
#include <utility>

#include "memory/MemoryManager.h"  

class Process;

enum class InstructionType { PRINT, DECLARE, ADD, SUBTRACT, SLEEP, FOR, READ, WRITE };

enum class ExecResult {
    Done,      // ran fine, move to the next instruction
    Sleep,     // it was a SLEEP, process should get blocked
    Violation  // access violation, process gets shut down 
};

struct Operand {
    bool isVar = false;
    std::string name;      // used if isVar
    uint16_t literal = 0;  // used if !isVar

    static Operand var(const std::string& n) { 
        Operand o; o.isVar = true; o.name = n; return o; 
    }

    static Operand lit(uint16_t v) { 
        Operand o; o.literal = v; return o; 
    }
};

class Instruction {
public:
    virtual ~Instruction() {}
    virtual InstructionType type() const = 0;

    virtual ExecResult execute(Process& proc, MemoryManager& mem) = 0;

    // for debugging and unit tests
    virtual std::string toString() const = 0;

protected:
    // Gets the value of an operand
    bool readOperand(Process& proc, MemoryManager& mem, const Operand& op, uint16_t& out);

    // Stores a value in a var. Declares it first if it's new.
    bool writeVar(Process& proc, MemoryManager& mem, const std::string& name, uint16_t value);
};

// PRINT("text" + var)  or just  PRINT("text")
class PrintInstruction : public Instruction {
public:
    PrintInstruction(const std::string& text, bool hasVar, const Operand& var)
        : text_(text), hasVar_(hasVar), var_(var) {}
    InstructionType type() const override { 
        return InstructionType::PRINT; 
    }

    ExecResult execute(Process& proc, MemoryManager& mem) override;
    std::string toString() const override;

private:
    std::string text_;
    bool hasVar_;
    Operand var_;
};

// DECLARE varA 10
class DeclareInstruction : public Instruction {
public:
    DeclareInstruction(const std::string& name, uint16_t value) : name_(name), value_(value) {}
    InstructionType type() const override { 
        return InstructionType::DECLARE; 
    }

    ExecResult execute(Process& proc, MemoryManager& mem) override;

    std::string toString() const override;

private:
    std::string name_;
    uint16_t value_;
};

// ADD dest a b  ->  dest = a + b 
class AddInstruction : public Instruction {
public:
    AddInstruction(const std::string& dest, const Operand& a, const Operand& b)
        : dest_(dest), a_(a), b_(b) {}
    InstructionType type() const override { 
        return InstructionType::ADD; 
    }

    ExecResult execute(Process& proc, MemoryManager& mem) override;

    std::string toString() const override;

    private:
    std::string dest_;
    Operand a_, b_;
};

// SUBTRACT dest a b  ->  dest = a - b  
class SubtractInstruction : public Instruction {
public:
    SubtractInstruction(const std::string& dest, const Operand& a, const Operand& b)
        : dest_(dest), a_(a), b_(b) {}
    InstructionType type() const override { 
        return InstructionType::SUBTRACT; 
    }
    ExecResult execute(Process& proc, MemoryManager& mem) override;

    std::string toString() const override;

private:
    std::string dest_;
    Operand a_, b_;
};

// SLEEP x  -> process sits out for x CPU ticks
class SleepInstruction : public Instruction {
public:
    explicit SleepInstruction(uint8_t ticks) : ticks_(ticks) {}
    InstructionType type() const override { 
        return InstructionType::SLEEP; 
    }
    
    ExecResult execute(Process& proc, MemoryManager& mem) override;
    std::string toString() const override;

private:
    uint8_t ticks_;
};

// READ
class ReadInstruction : public Instruction {
public:
    ReadInstruction(const std::string& var, uint32_t address) : var_(var), address_(address) {}
    InstructionType type() const override { 
        return InstructionType::READ; 
    }
    
    ExecResult execute(Process& proc, MemoryManager& mem) override;
    std::string toString() const override;

private:
    std::string var_;
    uint32_t address_;
};

// WRITE 
class WriteInstruction : public Instruction {
public:
    WriteInstruction(uint32_t address, const Operand& value) : address_(address), value_(value) {}
    InstructionType type() const override { 
        return InstructionType::WRITE; 
    }
    ExecResult execute(Process& proc, MemoryManager& mem) override;
    std::string toString() const override;

private:
    uint32_t address_;
    Operand value_;
};

class ForInstruction : public Instruction {
public:
    ForInstruction(std::vector<std::shared_ptr<Instruction>> body, uint32_t repeats)
        : body_(std::move(body)), repeats_(repeats) {}

    InstructionType type() const override { 
        return InstructionType::FOR; 
    }
    ExecResult execute(Process&, MemoryManager&) override { return ExecResult::Done; }
    std::string toString() const override;

    void appendExpanded(std::vector<std::shared_ptr<Instruction>>& out) const;
    
private:
    std::vector<std::shared_ptr<Instruction>> body_;
    uint32_t repeats_;
};