#include "memory/ReplacementPolicy.h"

#include <algorithm>
#include <cctype>
#include <list>
#include <unordered_map>

namespace {

// FIFO and LRU share the same ordered list; LRU additionally moves a frame to the back on access.
class OrderedPolicy : public ReplacementPolicy {
public:
    explicit OrderedPolicy(bool lru) : lru_(lru) {}

    void onLoad(int frame) override {
        onFree(frame);
        order_.push_back(frame);
        pos_[frame] = std::prev(order_.end());
    }
    void onAccess(int frame) override {
        if (!lru_) return;
        auto it = pos_.find(frame);
        if (it != pos_.end()) order_.splice(order_.end(), order_, it->second);
    }
    void onFree(int frame) override {
        auto it = pos_.find(frame);
        if (it != pos_.end()) {
            order_.erase(it->second);
            pos_.erase(it);
        }
    }
    int selectVictim(int excludedFrame) override {
        for (int f : order_)
            if (f != excludedFrame) return f;
        return -1;
    }
    const char* name() const override { return lru_ ? "lru" : "fifo"; }

private:
    bool lru_;
    std::list<int> order_;  // front = next victim
    std::unordered_map<int, std::list<int>::iterator> pos_;
};

}  // namespace

std::unique_ptr<ReplacementPolicy> makePolicy(const std::string& name) {
    std::string n = name;
    std::transform(n.begin(), n.end(), n.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return std::unique_ptr<ReplacementPolicy>(new OrderedPolicy(n == "lru"));
}
