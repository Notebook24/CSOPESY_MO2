#include "process/ProcessGenerator.h"

#include <chrono>
#include <utility>
#include <vector>

#include "config/Config.h"
#include "process/InstructionParser.h"

namespace {

std::atomic<int> g_nextPid{1};

// Chance that a random READ or WRITE uses an invalid memory address
const int kViolationChancePercent = 0;

const char* kVarNames[] = {"x", "y", "z", "a", "b", "c", "counter", "total"};
const int kNumVarNames = 8;

}  // namespace

ProcessGenerator::ProcessGenerator(const Config& cfg)
    : minIns_(cfg.minIns),
      maxIns_(cfg.maxIns),
      minMem_(cfg.minMemPerProc),
      maxMem_(cfg.maxMemPerProc),
      rng_(static_cast<uint64_t>(std::chrono::steady_clock::now().time_since_epoch().count())) {

    // Make sure the minimum value is not greater than the maximum
    if (minIns_ > maxIns_) std::swap(minIns_, maxIns_);
    if (minMem_ > maxMem_) std::swap(minMem_, maxMem_);
}

// Returns the next available PID
int ProcessGenerator::allocatePid() {
    return g_nextPid++;
}

// Checks if the memory size is within the allowed range and is a power of 2
bool ProcessGenerator::isValidMemSize(uint32_t bytes) {
    if (bytes < 64 || bytes > 65536) return false;
    return (bytes & (bytes - 1)) == 0;
}

// Generates a random number within the given range
uint64_t ProcessGenerator::randomBetween(uint64_t lo, uint64_t hi) {
    std::lock_guard<std::mutex> lk(rngMutex_);
    std::uniform_int_distribution<uint64_t> d(lo, hi);
    return d(rng_);
}

// Picks a random memory size from the allowed power-of-2 values
uint32_t ProcessGenerator::randomMemSize() {
    std::vector<uint32_t> sizes;

    for (uint32_t s = 64; s <= 65536; s <<= 1) {
        if (s >= minMem_ && s <= maxMem_) {
            sizes.push_back(s);
        }
    }

    // Use the minimum configured size if no valid size was found
    if (sizes.empty()) return minMem_;

    return sizes[randomBetween(0, sizes.size() - 1)];
}

// Creates one random instruction
std::shared_ptr<Instruction> ProcessGenerator::randomInstruction(uint32_t memBytes,
                                                                 const std::string& procName) {
    // Picks a random variable name
    auto randomVar = [&]() {
        return std::string(kVarNames[randomBetween(0, kNumVarNames - 1)]);
    };

    // Randomly picks either a variable or a number.
    auto randomOperand = [&]() {
        if (randomBetween(0, 1) == 0) {
            return Operand::var(randomVar());
        }

        return Operand::lit(static_cast<uint16_t>(randomBetween(0, 100)));
    };

    // Picks an even memory address.
    // Skip the first 64 bytes when possible because that area stores variables.
    // If the process only has 64 bytes, the whole memory area is used.
    auto randomAddress = [&]() -> uint32_t {
        // Sometimes use an invalid address to test memory access violations.
        if (randomBetween(0, 99) < static_cast<uint64_t>(kViolationChancePercent)) {
            return memBytes + static_cast<uint32_t>(randomBetween(0, 64)) * 2;
        }

        uint32_t lo = (memBytes > 64) ? 64 : 0;
        uint32_t hi = memBytes - 2;

        return static_cast<uint32_t>(randomBetween(lo / 2, hi / 2)) * 2;
    };

    // Randomly chooses which instruction to create.
    switch (randomBetween(0, 6)) {
        case 0:
            return std::make_shared<PrintInstruction>(
                "Hello world from " + procName + "!", false, Operand());

        case 1:
            return std::make_shared<DeclareInstruction>(
                randomVar(), static_cast<uint16_t>(randomBetween(0, 100)));

        case 2:
            return std::make_shared<AddInstruction>(
                randomVar(), randomOperand(), randomOperand());

        case 3:
            return std::make_shared<SubtractInstruction>(
                randomVar(), randomOperand(), randomOperand());

        case 4:
            return std::make_shared<SleepInstruction>(
                static_cast<uint8_t>(randomBetween(1, 5)));

        case 5:
            return std::make_shared<ReadInstruction>(randomVar(), randomAddress());

        default:
            return std::make_shared<WriteInstruction>(randomAddress(), randomOperand());
    }
}

// Builds a process using the given PID, name, and memory size.
std::shared_ptr<Process> ProcessGenerator::build(int pid, const std::string& name,
                                                 uint32_t memBytes) {
    // Picks how many instructions the process will have.
    uint64_t count = randomBetween(minIns_, maxIns_);

    std::vector<std::shared_ptr<Instruction>> list;
    list.reserve(static_cast<size_t>(count));

    // Fills the process with random instructions.
    while (list.size() < count) {
        uint64_t remaining = count - list.size();

        // About 1 in 10 times, add a small FOR loop that fits in what's left
        if (remaining >= 2 && randomBetween(0, 9) == 0) {
            uint64_t repeats = randomBetween(2, 4);
            uint64_t bodyLen = randomBetween(1, 3);
            if (bodyLen * repeats <= remaining) {
                std::vector<std::shared_ptr<Instruction>> body;
                for (uint64_t b = 0; b < bodyLen; ++b)
                    body.push_back(randomInstruction(memBytes, name));
                ForInstruction loop(body, static_cast<uint32_t>(repeats));
                loop.appendExpanded(list);   // unrolled, like screen -c does
                continue;
            }
        }
        list.push_back(randomInstruction(memBytes, name));
    }

    return std::make_shared<Process>(pid, name, memBytes, std::move(list));
}

// Creates a process with a random name and memory size.
std::shared_ptr<Process> ProcessGenerator::generate() {
    // Use the same PID for both the process name and its actual PID.
    int pid = allocatePid();

    std::string name = (pid < 10 ? "process0" : "process") + std::to_string(pid);

    return build(pid, name, randomMemSize());
}

// Creates a process with the given name and memory size.
std::shared_ptr<Process> ProcessGenerator::createRandom(const std::string& name,
                                                        uint32_t memBytes) {
    return build(allocatePid(), name, memBytes);
}

// Creates a process using the instructions provided by the user.
std::shared_ptr<Process> ProcessGenerator::createFromString(
    const std::string& name, uint32_t memBytes,
    const std::string& instructions, std::string& error) {

    std::vector<std::shared_ptr<Instruction>> list;

    // Stop if the instruction string contains an error.
    if (!InstructionParser::parse(instructions, list, error)) {
        return nullptr;
    }

    return std::make_shared<Process>(allocatePid(), name, memBytes, std::move(list));
}