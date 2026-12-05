#pragma once
#include <cstdint>
#include <memory>
#include <mutex>
#include <string>
#include <unordered_map>
#include <vector>

#include "memory/BackingStore.h"
#include "memory/DemandPager.h"
#include "memory/MemoryStats.h"
#include "memory/PageTable.h"
#include "memory/ReplacementPolicy.h"

class Config;

struct AccessResult {
    bool ok = false;          // false => ACCESS VIOLATION: shut the process down
    bool pageFault = false;   // true if a page fault was serviced during this access
    uint16_t value = 0;       // result of a read
    uint32_t badAddress = 0;  // offending address when ok == false
};

struct ProcessMemInfo {
    int pid = 0;
    std::string name;
    uint32_t virtualBytes = 0;   // size given in "screen -s"
    uint32_t residentBytes = 0;  // bytes currently in physical frames
    uint32_t residentPages = 0;
    uint32_t totalPages = 0;
};

// Simulated RAM + demand paging. Thread-safe: every public call takes one internal lock, so
// CPU worker threads (Dev2) may call read/write concurrently. One instance per emulator -
// Dev4 creates it after "initialize" and shares a pointer.
//
// Virtual address space of a process = [0, memBytes). By convention the first 64 bytes are the
// symbol table segment (variable i lives at address i*2, 32 variables max).
class MemoryManager {
public:
    MemoryManager(uint32_t totalBytes, uint32_t frameSize, const std::string& policy = "fifo",
                  const std::string& backingStorePath = "csopesy-backing-store.txt");
    explicit MemoryManager(const Config& cfg);  // max-overall-mem, mem-per-frame, replacement-policy

    // ---- process lifecycle ----
    // Creates the page table only; NO frames are allocated (pages arrive on demand).
    bool registerProcess(int pid, const std::string& name, uint32_t memBytes);
    // Frees the process's frames and removes its pages from the backing store.
    void unregisterProcess(int pid);
    bool isRegistered(int pid) const;

    // false if the process is larger than all of physical memory (it can never be fully
    // loaded, so the emulator treats it as unable to make progress).
    bool canRun(int pid) const;

    // ---- memory access (called by READ / WRITE / DECLARE) ----
    // Handles page faults internally and repeats until the page is resident, then performs the
    // access. If the address is outside [0, memBytes-2] the result has ok == false.
    AccessResult read(int pid, uint32_t address);
    AccessResult write(int pid, uint32_t address, uint16_t value);

    // ---- debugging / visualisation (process-smi, vmstat) ----
    MemorySnapshot snapshot() const;
    std::vector<ProcessMemInfo> processInfo() const;  // sorted by pid
    std::string frameTable() const;                   // one line per frame
    bool isResident(int pid, uint32_t page) const;
    uint32_t residentPagesOf(int pid) const;
    void flushBackingStore();  // make csopesy-backing-store.txt current
    const std::string& backingStorePath() const;

    // Number of accesses that had to service a page fault on the CALLING thread so far.
    // Each CPU core is its own thread, so this lets a core tell whether ITS last
    // instruction stalled on a page fault.
    static uint64_t threadFaults();

    uint32_t frameSize() const { return frameSize_; }
    uint32_t totalFrames() const { return totalFrames_; }
    uint32_t totalBytes() const { return totalBytes_; }
    const char* policyName() const { return policy_->name(); }

private:
    struct ProcRec {
        std::string name;
        uint32_t virtualBytes = 0;
    };
    AccessResult access(int pid, uint32_t address, bool isWrite, uint16_t value);

    uint32_t totalBytes_;
    uint32_t frameSize_;
    uint32_t totalFrames_;
    std::vector<uint8_t> ram_;
    std::vector<FrameInfo> frames_;
    std::unordered_map<int, PageTable> tables_;
    std::unordered_map<int, ProcRec> procs_;
    BackingStore store_;
    std::unique_ptr<ReplacementPolicy> policy_;
    MemoryStats stats_;
    std::unique_ptr<DemandPager> pager_;
    mutable std::mutex mtx_;
};