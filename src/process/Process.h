#pragma once
#include <cstdint>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

#include "memory/MemoryManager.h"
#include "process/Instruction.h"
#include "process/SymbolTable.h"
#include "scheduler/CpuWorker.h" 

enum class ProcessState {
    Ready,       // waiting in the queue
    Running,     // on a core
    Sleeping,    // in the middle of a SLEEP
    Finished,    // ran all instructions
    Terminated   // shut down because of a memory access violation
};

// The PCB. One of these per process.
class Process {
public:
    Process(int pid, const std::string& name, uint32_t memBytes,
            std::vector<std::shared_ptr<Instruction>> instructions);

    // Runs ONE instruction
    //   Continue -> keep going
    //   Blocked  -> sleeping, put me back in the queue
    //   Finished -> done OR shut down by a violation, don't requeue
    StepResult step(MemoryManager& mem);

    // ---- info for screen / process-smi / vmstat ----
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
    }          // -1 when not on a core
    
    void setCoreId(int id) { 
        coreId_ = id; 
    }

    SymbolTable& symbols() { 
        return symbols_; 
    }

    // sleep
    void setSleep(uint32_t ticks) { 
        sleepTicksLeft_ = ticks; 
    }

    // PRINT output
    void addLog(const std::string& message);   // adds the timestamp + core 
    
    std::vector<std::string> logs() const;     // returns a copy, thread safe

    // ---- memory access violation ----
    void flagViolation(uint32_t badAddress);

    bool hasViolation() const { 
        return violated_; 
    }
    
    std::string violationMessage() const;

private:
    int pid_;
    std::string name_;
    uint32_t memBytes_;
    ProcessState state_ = ProcessState::Ready;
    std::vector<std::shared_ptr<Instruction>> instructions_;  
    size_t ip_ = 0;
    uint32_t sleepTicksLeft_ = 0;
    int coreId_ = -1;
    SymbolTable symbols_;

    bool violated_ = false;
    std::string violationTime_;
    uint32_t violationAddress_ = 0;

    mutable std::mutex logMutex_;  
    std::vector<std::string> logs_;
};