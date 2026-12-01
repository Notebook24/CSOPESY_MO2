#pragma once
#include <cstdint>
#include <string>
#include <unordered_map>

class SymbolTable {
public:
    static constexpr int MAX_VARS = 32;
    static constexpr uint32_t BYTES_PER_VAR = 2;
    static constexpr uint32_t SEGMENT_BYTES = MAX_VARS * BYTES_PER_VAR;  // 64

    // slot of the variable, or -1 if it was never declared
    int find(const std::string& name) const;

    int declare(const std::string& name);

    bool isFull() const { 
        return static_cast<int>(slots_.size()) >= MAX_VARS; 
    }
    
    int size() const { 
        return static_cast<int>(slots_.size()); 
    }

    // address in the process's memory where this slot's value lives
    static uint32_t addressOf(int slot) { 
        return static_cast<uint32_t>(slot) * BYTES_PER_VAR; 
    }

private:
    std::unordered_map<std::string, int> slots_;
};