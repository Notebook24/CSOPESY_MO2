#pragma once
#include <memory>
#include <string>

// Chooses which physical frame to evict when no frame is free.
class ReplacementPolicy {
public:
    virtual ~ReplacementPolicy() = default;
    virtual void onLoad(int frame) = 0;    // a page was just placed in `frame`
    virtual void onAccess(int frame) = 0;  // `frame` was read/written
    virtual void onFree(int frame) = 0;    // `frame` no longer holds a page
    // Returns the frame to evict, never `excludedFrame` (-1 = no exclusion). -1 if none.
    virtual int selectVictim(int excludedFrame) = 0;
    virtual const char* name() const = 0;
};

// "fifo" (default) or "lru". Unknown names fall back to fifo.
std::unique_ptr<ReplacementPolicy> makePolicy(const std::string& name);
