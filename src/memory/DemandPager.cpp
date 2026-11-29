#include "memory/DemandPager.h"

#include <algorithm>

DemandPager::DemandPager(uint32_t frameSize, std::vector<uint8_t>& ram,
                         std::vector<FrameInfo>& frames,
                         std::unordered_map<int, PageTable>& tables, BackingStore& store,
                         ReplacementPolicy& policy, MemoryStats& stats)
    : frameSize_(frameSize), ram_(ram), frames_(frames), tables_(tables), store_(store),
      policy_(policy), stats_(stats) {}

int DemandPager::ensureResident(int pid, uint32_t page, int pinnedFrame, bool& faulted) {
    PageEntry& entry = tables_.at(pid).at(page);

    if (entry.valid) {  // hit
        policy_.onAccess(entry.frame);
        return entry.frame;
    }

    // ---- page fault ----
    faulted = true;
    ++stats_.pageFaults;

    int frame = findFreeFrame();
    if (frame < 0) frame = evictVictim(pinnedFrame);
    if (frame < 0) return -1;

    uint8_t* dst = &ram_[static_cast<size_t>(frame) * frameSize_];
    std::vector<uint8_t> data;
    if (store_.load(pid, page, data) && data.size() == frameSize_) {
        std::copy(data.begin(), data.end(), dst);
    } else {
        std::fill(dst, dst + frameSize_, 0);  // never written -> reads as 0
    }

    frames_[frame].used = true;
    frames_[frame].pid = pid;
    frames_[frame].page = page;
    entry.valid = true;
    entry.frame = frame;
    entry.dirty = false;
    policy_.onLoad(frame);
    ++stats_.pagesIn;
    return frame;
}

int DemandPager::findFreeFrame() const {
    for (size_t i = 0; i < frames_.size(); ++i)
        if (!frames_[i].used) return static_cast<int>(i);
    return -1;
}

int DemandPager::evictVictim(int pinnedFrame) {
    int victim = policy_.selectVictim(pinnedFrame);
    if (victim < 0) return -1;

    FrameInfo& fi = frames_[victim];
    PageEntry& ve = tables_.at(fi.pid).at(fi.page);
    if (ve.dirty) {
        const uint8_t* src = &ram_[static_cast<size_t>(victim) * frameSize_];
        store_.store(fi.pid, fi.page, std::vector<uint8_t>(src, src + frameSize_));
    }
    ve.valid = false;
    ve.frame = -1;
    ve.dirty = false;
    fi = FrameInfo{};
    policy_.onFree(victim);
    ++stats_.pagesOut;
    return victim;
}
