#pragma once
#include <cstdint>
#include <unordered_map>
#include <vector>

#include "memory/BackingStore.h"
#include "memory/MemoryStats.h"
#include "memory/PageTable.h"
#include "memory/ReplacementPolicy.h"

// Resolves page faults. Owned by MemoryManager, which holds its lock while calling in.
class DemandPager {
public:
    DemandPager(uint32_t frameSize, std::vector<uint8_t>& ram, std::vector<FrameInfo>& frames,
                std::unordered_map<int, PageTable>& tables, BackingStore& store,
                ReplacementPolicy& policy, MemoryStats& stats);

    // Guarantees (pid, page) sits in a physical frame and returns that frame.
    //  - already resident        -> no fault
    //  - not resident            -> PAGE FAULT: take a free frame, or evict a victim
    //                               (writing it to the backing store if dirty), then page in
    //                               from the backing store (or zero-fill if never written)
    // `pinnedFrame` can never be chosen as victim (used when an access spans two pages).
    // `faulted` is set to true when a fault happened. Returns -1 only if no frame can be found.
    int ensureResident(int pid, uint32_t page, int pinnedFrame, bool& faulted);

private:
    int findFreeFrame() const;
    int evictVictim(int pinnedFrame);

    uint32_t frameSize_;
    std::vector<uint8_t>& ram_;
    std::vector<FrameInfo>& frames_;
    std::unordered_map<int, PageTable>& tables_;
    BackingStore& store_;
    ReplacementPolicy& policy_;
    MemoryStats& stats_;
};
