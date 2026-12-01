#pragma once
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "memory/MemoryManager.h"
#include "memory/MemoryStats.h"

namespace csopesy {

// CPU-side numbers gathered by Console (from CpuClock + worker state).
struct CpuView {
    uint32_t numCpu = 0;
    uint32_t busyCores = 0;
    uint64_t idleTicks = 0;
    uint64_t activeTicks = 0;
    uint64_t totalTicks = 0;
    std::size_t activeProcs = 0;    // currently on a core
    std::size_t inactiveProcs = 0;  // unfinished but waiting (ready / sleeping)
};

// Summarized view (nvidia-smi style).
std::string processSmiText(const MemorySnapshot& mem, const std::vector<ProcessMemInfo>& procs,
                           const CpuView& cpu);

// Detailed view (vmstat style).
std::string vmstatText(const MemorySnapshot& mem, const CpuView& cpu);

}  // namespace csopesy