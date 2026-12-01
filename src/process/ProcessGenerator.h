#pragma once
#include <atomic>
#include <cstdint>
#include <memory>
#include <mutex>
#include <random>
#include <string>

#include "process/Process.h"

class Config;

// Creates processes for the console and scheduler
class ProcessGenerator {
public:
    // Gets the process settings from the config
    explicit ProcessGenerator(const Config& cfg);

    // Creates a process with a random name, memory size, and instructions
    std::shared_ptr<Process> generate();

    // Creates a process with the given name and memory size but uses randomly generated instructions
    std::shared_ptr<Process> createRandom(const std::string& name, uint32_t memBytes);

    // Creates a process using the instructions entered in screen -c
    // Returns nullptr if the instructions are invalid.
    std::shared_ptr<Process> createFromString(const std::string& name, uint32_t memBytes,
                                              const std::string& instructions, std::string& error);

    // Checks if the memory size follows the allowed limits and is a power of 2
    static bool isValidMemSize(uint32_t bytes);

    // Assigns the next available PID
    static int allocatePid();

private:
    std::shared_ptr<Instruction> randomInstruction(uint32_t memBytes, const std::string& procName);
    std::shared_ptr<Process> build(int pid, const std::string& name, uint32_t memBytes);
    uint32_t randomMemSize();
    uint64_t randomBetween(uint64_t lo, uint64_t hi);

    uint64_t minIns_, maxIns_;
    uint32_t minMem_, maxMem_;

    std::mt19937_64 rng_;
    std::mutex rngMutex_;  // protects the random number generator when multiple threads use it
};