#pragma once

#include <cstdint>

#include "Scheduler.h"

// Round Robin: a process runs for at most quantum-cycles CPU cycles,
// then goes to the back of the queue.
class RRScheduler : public Scheduler {
public:
    explicit RRScheduler(uint64_t quantumCycles);
    uint64_t getQuantum() const override;
    std::string getName() const override;

private:
    uint64_t quantum;
};
