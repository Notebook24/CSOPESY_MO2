#pragma once

#include "Scheduler.h"

// First Come First Served: a process keeps its core until it finishes.
class FCFSScheduler : public Scheduler {
public:
    uint64_t getQuantum() const override;
    std::string getName() const override;
};
