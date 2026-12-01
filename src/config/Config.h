#pragma once
#include <cstdint>
#include <string>

// Holds every parameter from config.txt (MO1 + MO2).
// Typical use (Dev4, inside the "initialize" command):
//     std::string err;
//     if (!Config::get().load("config.txt", err)) { std::cout << err << "\n"; }
class Config {
public:
    // ---- MO1 ----
    uint32_t numCpu = 1;            // [1, 128]
    std::string scheduler = "fcfs"; // "fcfs" | "rr"
    uint64_t quantumCycles = 1;     // [1, 2^32]
    uint64_t batchProcessFreq = 1;  // [1, 2^32]
    uint64_t minIns = 1;            // [1, 2^32]
    uint64_t maxIns = 1;            // [1, 2^32]
    uint64_t delaysPerExec = 0;     // [0, 2^32]

    // ---- MO2 (all powers of 2 within [2^6, 2^16]) ----
    uint32_t maxOverallMem = 1024;
    uint32_t memPerFrame = 64;
    uint32_t minMemPerProc = 64;
    uint32_t maxMemPerProc = 64;

    // ---- Optional extra key: "replacement-policy" ("fifo" | "lru"), default fifo ----
    std::string replacementPolicy = "fifo";

    static Config& get();  // shared instance

    // Reads and validates the file. On failure returns false, fills `error`,
    // and leaves the current values untouched.
    bool load(const std::string& path, std::string& error);

    bool isLoaded() const { return loaded_; }
    uint32_t totalFrames() const { return memPerFrame ? maxOverallMem / memPerFrame : 0; }
    std::string summary() const;

private:
    bool loaded_ = false;
};
