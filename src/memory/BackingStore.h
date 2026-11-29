#pragma once
#include <chrono>
#include <cstdint>
#include <map>
#include <string>
#include <vector>

// The "disk". Evicted pages are kept here and mirrored to csopesy-backing-store.txt:
//     pid <pid> page <page> data <hex bytes>
// The file is rewritten at most every ~250 ms while the emulator runs (rewriting on every
// eviction would be too slow), plus whenever flush() is called. Call flush() from the
// process-smi / vmstat commands and at shutdown so the file is always up to date when viewed.
// NOT thread-safe by itself: MemoryManager serialises all access.
class BackingStore {
public:
    explicit BackingStore(std::string path = "csopesy-backing-store.txt");
    ~BackingStore();

    void store(int pid, uint32_t page, const std::vector<uint8_t>& data);
    bool load(int pid, uint32_t page, std::vector<uint8_t>& out) const;
    void removeProcess(int pid);
    void clear();
    void flush();  // force-write the file now

    size_t entryCount() const { return pages_.size(); }
    const std::string& path() const { return path_; }

private:
    static uint64_t key(int pid, uint32_t page) {
        return (static_cast<uint64_t>(static_cast<uint32_t>(pid)) << 32) | page;
    }
    void maybeFlush();

    std::string path_;
    std::map<uint64_t, std::vector<uint8_t>> pages_;
    bool dirty_ = false;
    std::chrono::steady_clock::time_point lastFlush_{};
};
