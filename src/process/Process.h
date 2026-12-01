#pragma once

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

#include "memory/MemoryManager.h"
#include "process/Instruction.h"
#include "process/SymbolTable.h"
#include "scheduler/StepResult.h"

enum class ProcessState {
    Ready,       // waiting for its turn
    Running,     // currently running on a core
    Sleeping,    // waiting for its SLEEP time to finish
    Finished,    // completed all instructions
    Terminated   // stopped because of a memory access violation
};

// Stores the information and current state of a process.
class Process {
public:
    Process(int pid, const std::string& name, uint32_t memBytes,
            std::vector<std::shared_ptr<Instruction>> instructions);

    // Executes the next instruction.
    // Continue means it can keep running.
    // Blocked means it needs to wait.
    // Finished means it should no longer be scheduled.
    StepResult step(MemoryManager& mem);

    // Basic process information
    int pid() const {
        return pid_;
    }

    const std::string& name() const {
        return name_;
    }

    uint32_t memBytes() const {
        return memBytes_;
    }

    ProcessState state() const {
        return state_;
    }

    void setState(ProcessState s) {
        state_ = s;
    }

    size_t instructionPointer() const {
        return ip_;
    }

    size_t totalInstructions() const {
        return instructions_.size();
    }

    int coreId() const {
        return coreId_;
    }  // -1 means it is not assigned to a core

    void setCoreId(int id) {
        coreId_ = id;
    }

    SymbolTable& symbols() {
        return symbols_;
    }

    // Sets how many ticks the process needs to sleep.
    void setSleep(uint32_t ticks) {
        sleepTicksLeft_ = ticks;
    }

    // Stores PRINT output with its timestamp and core ID.
    void addLog(const std::string& message);

    // Returns the process logs.
    std::vector<std::string> logs() const;

    // Stores information about a memory access violation.
    void flagViolation(uint32_t badAddress);

    bool hasViolation() const {
        return violated_;
    }

    std::string violationMessage() const;

private:
    int pid_;
    std::string name_;
    uint32_t memBytes_;

    std::atomic<ProcessState> state_{ProcessState::Ready};
    std::vector<std::shared_ptr<Instruction>> instructions_;
    std::atomic<size_t> ip_{0};
    uint32_t sleepTicksLeft_ = 0;
    std::atomic<int> coreId_{-1};
    SymbolTable symbols_;

    std::atomic<bool> violated_{false};
    std::string violationTime_;
    uint32_t violationAddress_ = 0;

    mutable std::mutex logMutex_;
    std::vector<std::string> logs_;
};