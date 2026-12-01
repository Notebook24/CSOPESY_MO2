#pragma once

#include <atomic>
#include <cstdint>

// Counts CPU ticks for vmstat. One tick = one pass of a core's loop.
// Shared by all CpuWorkers, so the counters are atomic.
class CpuClock {
public:
    CpuClock();

    void recordActiveTick(); // a core executed an instruction
    void recordIdleTick();   // a core had nothing to run

    uint64_t getActiveTicks() const;
    uint64_t getIdleTicks() const;
    uint64_t getTotalTicks() const; // active + idle

    void reset();

private:
    std::atomic<uint64_t> activeTicks;
    std::atomic<uint64_t> idleTicks;
};
