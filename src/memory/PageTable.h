#pragma once
#include <cstdint>
#include <vector>

// One entry per virtual page of a process.
struct PageEntry {
    bool valid = false;  // true = page currently sits in a physical frame
    int frame = -1;      // frame index when valid
    bool dirty = false;  // modified since it was loaded (must be written to backing store on eviction)
};

// One entry per physical frame.
struct FrameInfo {
    bool used = false;
    int pid = -1;
    uint32_t page = 0;
};

class PageTable {
public:
    PageTable() = default;
    explicit PageTable(uint32_t pages) : entries_(pages) {}

    uint32_t numPages() const { return static_cast<uint32_t>(entries_.size()); }
    PageEntry& at(uint32_t page) { return entries_.at(page); }
    const PageEntry& at(uint32_t page) const { return entries_.at(page); }
    uint32_t residentPages() const;

private:
    std::vector<PageEntry> entries_;
};
