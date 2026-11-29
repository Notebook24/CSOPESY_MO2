#pragma once
#include <cstdint>
#include <string>

// Running counters, owned by MemoryManager.
struct MemoryStats {
    uint64_t pagesIn = 0;     // "Num paged in"
    uint64_t pagesOut = 0;    // "Num paged out"
    uint64_t pageFaults = 0;
};

// A consistent copy of everything vmstat / process-smi need about memory.
struct MemorySnapshot {
    uint64_t totalBytes = 0;
    uint64_t usedBytes = 0;
    uint64_t freeBytes = 0;
    uint32_t totalFrames = 0;
    uint32_t usedFrames = 0;
    uint32_t freeFrames = 0;
    uint64_t pagesIn = 0;
    uint64_t pagesOut = 0;
    uint64_t pageFaults = 0;
};

// The memory lines of vmstat (total/used/free memory, paged in/out, page faults).
// Dev4 prints these and adds the CPU tick lines from Dev2's CpuClock.
std::string formatMemoryLines(const MemorySnapshot& s);
