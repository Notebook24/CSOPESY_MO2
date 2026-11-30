#include "FCFSScheduler.h"

uint64_t FCFSScheduler::getQuantum() const {
    return 0; // 0 = no quantum, run to completion
}

std::string FCFSScheduler::getName() const {
    return "fcfs";
}
