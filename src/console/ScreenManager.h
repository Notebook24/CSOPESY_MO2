#pragma once
#include <cstddef>
#include <cstdint>
#include <memory>
#include <mutex>
#include <string>
#include <unordered_map>
#include <vector>

class Process;
class MemoryManager;
class Scheduler;
class ProcessGenerator;

namespace csopesy {

// Index = core id, nullptr = idle core. Built by Console from the CPU workers.
using CoreView = std::vector<std::shared_ptr<Process>>;

// Keeps track of every process ever created and implements the screen commands.
class ScreenManager {
public:
    ScreenManager(MemoryManager& mem, Scheduler& sched, ProcessGenerator& gen);

    // screen -s : random instructions. Returns nullptr and fills `error` on failure.
    std::shared_ptr<Process> createRandom(const std::string& name, uint32_t memBytes,
                                          std::string& error);
    // screen -c : user-defined instructions.
    std::shared_ptr<Process> createFromString(const std::string& name, uint32_t memBytes,
                                              const std::string& instructions, std::string& error);
    // scheduler-start : fully random process (name, memory, instructions).
    std::shared_ptr<Process> createGenerated();

    // screen -r : returns the process to attach to, or nullptr with `message` to print.
    std::shared_ptr<Process> resume(const std::string& name, std::string& message);

    void markFinished(int pid);  // called by the CPU step hook

    std::string renderList(const CoreView& cores) const;          // screen -ls / report-util
    std::string renderProcessScreen(const Process& p) const;      // process-smi inside a screen
    void countActive(const CoreView& cores, std::size_t& active, std::size_t& inactive) const;

private:
    struct Stamp {
        std::string created;
        std::string finished;
    };

    std::shared_ptr<Process> adopt(std::shared_ptr<Process> p, std::string& error);
    std::shared_ptr<Process> find(const std::string& name) const;

    MemoryManager& mem_;
    Scheduler& sched_;
    ProcessGenerator& gen_;

    mutable std::mutex m_;
    std::vector<std::shared_ptr<Process>> procs_;
    std::unordered_map<int, Stamp> stamps_;
};

}  // namespace csopesy