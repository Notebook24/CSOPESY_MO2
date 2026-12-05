#include "process/Process.h"

#include <utility>

#include "util/HexUtil.h"
#include "util/TimeUtil.h"

Process::Process(int pid, const std::string& name, uint32_t memBytes,
                 std::vector<std::shared_ptr<Instruction>> instructions)
    : pid_(pid), name_(name), memBytes_(memBytes), instructions_(std::move(instructions)),
      symbols_(memBytes) {}

// Runs the next instruction and updates the process state
StepResult Process::step(MemoryManager& mem) {
    // Stop if the process is already finished or terminated
    if (state_ == ProcessState::Finished || state_ == ProcessState::Terminated) {
        return StepResult::Finished;
    }

    // Decrease the remaining sleep time
    if (sleepTicksLeft_ > 0) {
        --sleepTicksLeft_;
        state_ = ProcessState::Sleeping;
        return StepResult::Blocked;
    }

    // Finish the process if there are no more instructions
    if (ip_ >= instructions_.size()) {
        state_ = ProcessState::Finished;
        mem.unregisterProcess(pid_);
        return StepResult::Finished;
    }

    // Memory deadlock: this process is larger than all of physical memory and RAM is
    // full, so it can never get the pages it needs. It makes no progress.
    if (!mem.canRun(pid_)) {
        state_ = ProcessState::Ready;
        return StepResult::Stalled;
    }

    // Execute the current instruction.
    state_ = ProcessState::Running;
    ExecResult r = instructions_[ip_]->execute(*this, mem);

    // Stop the process if the instruction caused a memory violation
    if (r == ExecResult::Violation) {
        state_ = ProcessState::Terminated;
        mem.unregisterProcess(pid_);
        return StepResult::Finished;
    }

    // Move to the next instruction
    ++ip_;

    // Pause the process if the instruction is SLEEP
    if (r == ExecResult::Sleep) {
        state_ = ProcessState::Sleeping;
        return StepResult::Blocked;
    }

    // Finish the process if that was its last instruction
    if (ip_ >= instructions_.size()) {
        state_ = ProcessState::Finished;
        mem.unregisterProcess(pid_);
        return StepResult::Finished;
    }

    return StepResult::Continue;
}

// Adds a timestamp and the current core ID to the PRINT output
void Process::addLog(const std::string& message) {
    std::string line = "(" + TimeUtil::nowTimestamp() + ") Core:" + std::to_string(coreId_) +
                       " \"" + message + "\"";

    std::lock_guard<std::mutex> lk(logMutex_);
    logs_.push_back(line);
}

// Returns a copy of the logs
std::vector<std::string> Process::logs() const {
    std::lock_guard<std::mutex> lk(logMutex_);
    return logs_;
}

// Saves the time and address of the first memory access violation
void Process::flagViolation(uint32_t badAddress) {
    if (violated_) return;

    violationTime_ = TimeUtil::nowHMS();
    violationAddress_ = badAddress;
    violated_ = true;
}

// Creates the message shown when the process has a memory access violation
std::string Process::violationMessage() const {
    return "Process " + name_ + " shut down due to memory access violation error that occurred at " +
           violationTime_ + ". " + HexUtil::toHex(violationAddress_) + " invalid.";
}