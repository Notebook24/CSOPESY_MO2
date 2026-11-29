#include "memory/BackingStore.h"

#include <fstream>

BackingStore::BackingStore(std::string path) : path_(std::move(path)) {
    dirty_ = true;
    flush();  // start every run with a fresh, empty file
}

BackingStore::~BackingStore() { flush(); }

void BackingStore::store(int pid, uint32_t page, const std::vector<uint8_t>& data) {
    pages_[key(pid, page)] = data;
    dirty_ = true;
    maybeFlush();
}

bool BackingStore::load(int pid, uint32_t page, std::vector<uint8_t>& out) const {
    auto it = pages_.find(key(pid, page));
    if (it == pages_.end()) return false;
    out = it->second;
    return true;
}

void BackingStore::removeProcess(int pid) {
    uint64_t lo = key(pid, 0), hi = key(pid, 0xFFFFFFFFu);
    auto b = pages_.lower_bound(lo);
    auto e = pages_.upper_bound(hi);
    if (b != e) {
        pages_.erase(b, e);
        dirty_ = true;
        maybeFlush();
    }
}

void BackingStore::clear() {
    pages_.clear();
    dirty_ = true;
    flush();
}

void BackingStore::maybeFlush() {
    auto now = std::chrono::steady_clock::now();
    if (now - lastFlush_ >= std::chrono::milliseconds(250)) flush();
}

void BackingStore::flush() {
    if (!dirty_) return;
    static const char* digits = "0123456789ABCDEF";
    std::ofstream out(path_, std::ios::trunc);
    out << "# CSOPESY backing store (evicted pages)\n";
    out << "# format: pid <pid> page <page> data <hex bytes>\n";
    for (const auto& kv : pages_) {
        out << "pid " << static_cast<int>(kv.first >> 32) << " page "
            << static_cast<uint32_t>(kv.first & 0xFFFFFFFFu) << " data ";
        std::string hex;
        hex.reserve(kv.second.size() * 2);
        for (uint8_t b : kv.second) {
            hex.push_back(digits[b >> 4]);
            hex.push_back(digits[b & 0xF]);
        }
        out << hex << "\n";
    }
    dirty_ = false;
    lastFlush_ = std::chrono::steady_clock::now();
}
