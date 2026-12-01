#include "RRScheduler.h"

RRScheduler::RRScheduler(uint64_t quantumCycles) {
    // quantum-cycles range is [1, 2^32]. 0 would mean "no limit", so force at least 1.
    if (quantumCycles < 1) {
        quantumCycles = 1;
    }
    quantum = quantumCycles;
}

uint64_t RRScheduler::getQuantum() const {
    return quantum;
}

std::string RRScheduler::getName() const {
    return "rr";
}
