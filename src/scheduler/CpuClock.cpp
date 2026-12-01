#include "CpuClock.h"

CpuClock::CpuClock() : activeTicks(0), idleTicks(0) {}

void CpuClock::recordActiveTick() {
    activeTicks++;
}

void CpuClock::recordIdleTick() {
    idleTicks++;
}

uint64_t CpuClock::getActiveTicks() const {
    return activeTicks.load();
}

uint64_t CpuClock::getIdleTicks() const {
    return idleTicks.load();
}

uint64_t CpuClock::getTotalTicks() const {
    return activeTicks.load() + idleTicks.load();
}

void CpuClock::reset() {
    activeTicks = 0;
    idleTicks = 0;
}
