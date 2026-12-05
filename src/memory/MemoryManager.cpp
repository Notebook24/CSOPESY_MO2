#include "memory/MemoryManager.h"

#include <algorithm>
#include <sstream>
#include <stdexcept>

#include "config/Config.h"

namespace {
// Counts page faults serviced on this thread (one thread = one CPU core).
thread_local uint64_t g_threadFaults = 0;
}  // namespace

uint64_t MemoryManager::threadFaults() { return g_threadFaults; }

MemoryManager::MemoryManager(uint32_t totalBytes, uint32_t frameSize, const std::string& policy,
                             const std::string& backingStorePath)
    : totalBytes_(totalBytes), frameSize_(frameSize), totalFrames_(0),
      store_(backingStorePath), policy_(makePolicy(policy)) {
    if (frameSize == 0 || totalBytes == 0 || frameSize > totalBytes || totalBytes % frameSize != 0)
        throw std::invalid_argument("total memory must be a non-zero multiple of the frame size");
    totalFrames_ = totalBytes / frameSize;
    ram_.assign(totalBytes, 0);
    frames_.assign(totalFrames_, FrameInfo{});
    pager_.reset(new DemandPager(frameSize_, ram_, frames_, tables_, store_, *policy_, stats_));
}

MemoryManager::MemoryManager(const Config& cfg)
    : MemoryManager(cfg.maxOverallMem, cfg.memPerFrame, cfg.replacementPolicy) {}

bool MemoryManager::registerProcess(int pid, const std::string& name, uint32_t memBytes) {
    std::lock_guard<std::mutex> lk(mtx_);
    if (memBytes == 0 || procs_.count(pid)) return false;
    uint32_t pages = (memBytes + frameSize_ - 1) / frameSize_;
    tables_.emplace(pid, PageTable(pages));
    procs_[pid] = ProcRec{name, memBytes};
    return true;
}

void MemoryManager::unregisterProcess(int pid) {
    std::lock_guard<std::mutex> lk(mtx_);
    auto it = tables_.find(pid);
    if (it == tables_.end()) return;
    for (uint32_t p = 0; p < it->second.numPages(); ++p) {
        const PageEntry& e = it->second.at(p);
        if (e.valid) {
            frames_[e.frame] = FrameInfo{};
            policy_->onFree(e.frame);
        }
    }
    tables_.erase(it);
    procs_.erase(pid);
    store_.removeProcess(pid);
}

bool MemoryManager::isRegistered(int pid) const {
    std::lock_guard<std::mutex> lk(mtx_);
    return procs_.count(pid) != 0;
}

bool MemoryManager::canRun(int pid) const {
    std::lock_guard<std::mutex> lk(mtx_);
    auto it = procs_.find(pid);
    if (it == procs_.end()) return true;
    if (it->second.virtualBytes <= totalBytes_) return true;  // fits in RAM: pager can evict
    for (const auto& f : frames_)
        if (!f.used) return true;                             // a free frame is still left
    return false;                                             // RAM full: deadlock
}

AccessResult MemoryManager::read(int pid, uint32_t address) {
    std::lock_guard<std::mutex> lk(mtx_);
    return access(pid, address, false, 0);
}

AccessResult MemoryManager::write(int pid, uint32_t address, uint16_t value) {
    std::lock_guard<std::mutex> lk(mtx_);
    return access(pid, address, true, value);
}

// Caller holds mtx_.
AccessResult MemoryManager::access(int pid, uint32_t address, bool isWrite, uint16_t value) {
    AccessResult r;
    r.badAddress = address;

    auto pit = procs_.find(pid);
    if (pit == procs_.end()) return r;
    if (static_cast<uint64_t>(address) + 2 > pit->second.virtualBytes) return r;  // violation

    PageTable& pt = tables_.at(pid);
    uint32_t page = address / frameSize_;
    uint32_t off = address % frameSize_;
    bool faulted = false;

    int f1 = pager_->ensureResident(pid, page, -1, faulted);
    if (f1 < 0) return r;

    // A uint16 at the very end of a page spills its 2nd byte into the next page.
    uint32_t page2 = page, off2 = off + 1;
    int f2 = f1;
    if (off + 1 >= frameSize_) {
        page2 = page + 1;
        off2 = 0;
        f2 = pager_->ensureResident(pid, page2, f1, faulted);  // f1 is pinned
        if (f2 < 0) return r;
    }

    // Remember (per thread/core) that this access had to wait for a page fault.
    if (faulted) ++g_threadFaults;

    uint8_t* b0 = &ram_[static_cast<size_t>(f1) * frameSize_ + off];
    uint8_t* b1 = &ram_[static_cast<size_t>(f2) * frameSize_ + off2];
    if (isWrite) {
        *b0 = static_cast<uint8_t>(value & 0xFF);
        *b1 = static_cast<uint8_t>(value >> 8);
        pt.at(page).dirty = true;
        pt.at(page2).dirty = true;
    } else {
        r.value = static_cast<uint16_t>(*b0 | (*b1 << 8));
    }
    r.ok = true;
    r.badAddress = 0;
    r.pageFault = faulted;
    return r;
}

MemorySnapshot MemoryManager::snapshot() const {
    std::lock_guard<std::mutex> lk(mtx_);
    MemorySnapshot s;
    s.totalFrames = totalFrames_;
    for (const auto& f : frames_)
        if (f.used) ++s.usedFrames;
    s.freeFrames = totalFrames_ - s.usedFrames;
    s.totalBytes = totalBytes_;
    s.usedBytes = static_cast<uint64_t>(s.usedFrames) * frameSize_;
    s.freeBytes = static_cast<uint64_t>(s.freeFrames) * frameSize_;
    s.pagesIn = stats_.pagesIn;
    s.pagesOut = stats_.pagesOut;
    s.pageFaults = stats_.pageFaults;
    return s;
}

std::vector<ProcessMemInfo> MemoryManager::processInfo() const {
    std::lock_guard<std::mutex> lk(mtx_);
    std::vector<ProcessMemInfo> out;
    for (const auto& kv : procs_) {
        const PageTable& pt = tables_.at(kv.first);
        ProcessMemInfo i;
        i.pid = kv.first;
        i.name = kv.second.name;
        i.virtualBytes = kv.second.virtualBytes;
        i.totalPages = pt.numPages();
        i.residentPages = pt.residentPages();
        i.residentBytes = i.residentPages * frameSize_;
        out.push_back(i);
    }
    std::sort(out.begin(), out.end(),
              [](const ProcessMemInfo& a, const ProcessMemInfo& b) { return a.pid < b.pid; });
    return out;
}

std::string MemoryManager::frameTable() const {
    std::lock_guard<std::mutex> lk(mtx_);
    std::ostringstream o;
    for (uint32_t i = 0; i < totalFrames_; ++i) {
        o << "Frame " << i << ": ";
        if (!frames_[i].used) {
            o << "free\n";
        } else {
            auto it = procs_.find(frames_[i].pid);
            o << (it != procs_.end() ? it->second.name : std::string("?")) << " (pid "
              << frames_[i].pid << ") page " << frames_[i].page << "\n";
        }
    }
    return o.str();
}

bool MemoryManager::isResident(int pid, uint32_t page) const {
    std::lock_guard<std::mutex> lk(mtx_);
    auto it = tables_.find(pid);
    if (it == tables_.end() || page >= it->second.numPages()) return false;
    return it->second.at(page).valid;
}

uint32_t MemoryManager::residentPagesOf(int pid) const {
    std::lock_guard<std::mutex> lk(mtx_);
    auto it = tables_.find(pid);
    if (it == tables_.end()) return 0;
    return it->second.residentPages();
}

void MemoryManager::flushBackingStore() {
    std::lock_guard<std::mutex> lk(mtx_);
    store_.flush();
}

const std::string& MemoryManager::backingStorePath() const { return store_.path(); }