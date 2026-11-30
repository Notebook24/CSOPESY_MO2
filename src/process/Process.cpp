
#include "process/Process.h"
#include "util/TimeUtil.h"

#include <iomanip>
#include <sstream>
#include <utility>

// Constructor
Process::Process(int pid, const std::string& name, uint32_t memBytes,
                 std::vector<std::shared_ptr<Instruction>> instructions)
    : pid_(pid),
      name_(name),
      memBytes_(memBytes),
      instructions_(std::move(instructions)) {
}

// Execute ONE instruction.
StepResult Process::step(MemoryManager& mem) {

    // Check if the process has already ended.
    if (state_ == ProcessState::Finished ||
        state_ == ProcessState::Terminated) {
        return StepResult::Finished;
    }

    // Check if there are instructions left.
    if (ip_ >= instructions_.size()) {
        state_ = ProcessState::Finished;
        coreId_ = -1;

        if (mem.isRegistered(pid_)) {
            mem.unregisterProcess(pid_);
        }

        return StepResult::Finished;
    }

    // Mark the process as running.
    state_ = ProcessState::Running;

    // Get the current instruction.
    std::shared_ptr<Instruction> instruction = instructions_[ip_];

    // Execute the instruction.
    ExecResult result = instruction->execute(*this, mem);

    // Handle the result.
    switch (result) {

        case ExecResult::Done:

            // Move to the next instruction.
            ip_++;

            // Check if all instructions are completed.
            if (ip_ >= instructions_.size()) {
                state_ = ProcessState::Finished;
                coreId_ = -1;

                if (mem.isRegistered(pid_)) {
                    mem.unregisterProcess(pid_);
                }

                return StepResult::Finished;
            }

            return StepResult::Continue;

        case ExecResult::Sleep:

            // Move past the SLEEP instruction.
            ip_++;

            // Mark the process as sleeping.
            state_ = ProcessState::Sleeping;
            coreId_ = -1;

            return StepResult::Blocked;

        case ExecResult::Violation:

            // Terminate the process due to memory access violation.
            state_ = ProcessState::Terminated;
            coreId_ = -1;

            if (mem.isRegistered(pid_)) {
                mem.unregisterProcess(pid_);
            }

            return StepResult::Finished;
    }

    return StepResult::Finished;
}

// Add a message to the process log.
void Process::addLog(const std::string& message) {

    std::lock_guard<std::mutex> lock(logMutex_);

    std::ostringstream output;

    output << "[" << TimeUtil::nowTimestamp() << "] ";

    if (coreId_ >= 0) {
        output << "[Core " << coreId_ << "] ";
    }

    output << message;

    logs_.push_back(output.str());
}

// Return a copy of the process logs.
std::vector<std::string> Process::logs() const {

    std::lock_guard<std::mutex> lock(logMutex_);

    return logs_;
}

// Record a memory access violation.
void Process::flagViolation(uint32_t badAddress) {

    if (violated_) {
        return;
    }

    violated_ = true;
    violationTime_ = TimeUtil::nowHMS();
    violationAddress_ = badAddress;
}

// Generate the memory access violation message.
std::string Process::violationMessage() const {

    std::ostringstream output;

    output << "Process " << name_
           << " shut down due to memory access violation error that occurred at "
           << violationTime_ << ". ";

    output << "0x"
           << std::uppercase
           << std::hex
           << violationAddress_
           << " invalid.";

    return output.str();
}
