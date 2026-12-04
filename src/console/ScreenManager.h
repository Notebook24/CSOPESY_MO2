#pragma once
#include <atomic>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include "config/Config.h"
#include "memory/MemoryManager.h"
#include "process/Process.h"
#include "process/ProcessGenerator.h"
#include "scheduler/CpuClock.h"
#include "scheduler/CpuWorker.h"
#include "scheduler/Scheduler.h"

// Owns everything that exists after "initialize": config, memory manager, scheduler,
// CPU workers, clock, process generator and the list of all processes ("screens").
class ScreenManager {
public:
    // Real time of one CPU cycle. Change this to make the emulator faster/slower.
    static constexpr int TICK_MS = 10;

    struct Entry {
        std::shared_ptr<Process> proc;
        std::string created;  // timestamp shown in "screen -ls"
    };

    enum class CreateStatus { Ok, DuplicateName, InvalidMemory, InvalidInstructions };

    ScreenManager();
    ~ScreenManager();
    ScreenManager(const ScreenManager&) = delete;
    ScreenManager& operator=(const ScreenManager&) = delete;

    // Reads config.txt and builds memory manager, scheduler and CPU workers.
    bool initialize(const std::string& configPath, std::string& error);
    bool isInitialized() const { return initialized_; }
    void shutdown();

    // ---- process creation ----
    CreateStatus createRandomProcess(const std::string& name, uint32_t memBytes,
                                     std::shared_ptr<Process>& out);
    CreateStatus createCustomProcess(const std::string& name, uint32_t memBytes,
                                     const std::string& instructions,
                                     std::shared_ptr<Process>& out, std::string& error);

    std::shared_ptr<Process> find(const std::string& name) const;
    std::vector<Entry> entries() const;  // copy, safe to iterate

    // ---- scheduler-start / scheduler-stop ----
    bool startGenerator();  // false if already running
    bool stopGenerator();   // false if it was not running
    bool isGeneratorRunning() const { return genRunning_; }

    // ---- stats for screen -ls, process-smi, vmstat ----
    MemoryManager& memory() { return *memory_; }
    CpuClock& clock() { return *clock_; }
    const Config& config() const { return *cfg_; }
    int numCores() const { return static_cast<int>(workers_.size()); }
    // Cores whose current process holds at least one page in physical memory.
    int busyCores() const;
    void countProcesses(int& active, int& inactive, int& finished, int& terminated) const;

    std::string utilizationReport() const;               // text of "screen -ls"
    bool saveReport(const std::string& path) const;      // "report-util"

private:
    void admit(const std::shared_ptr<Process>& p);
    void generatorLoop();

    bool initialized_ = false;
    const Config* cfg_ = nullptr;

    std::unique_ptr<CpuClock> clock_;
    std::unique_ptr<Scheduler> scheduler_;
    std::unique_ptr<MemoryManager> memory_;
    std::unique_ptr<ProcessGenerator> generator_;

    mutable std::mutex mtx_;
    std::vector<Entry> entries_;

    std::atomic<bool> genRunning_{false};
    std::thread genThread_;

    // One slot per core: pid of the process currently on that core, or -1 if the core is idle.
    // Declared before workers_ so it outlives them (workers_ is destroyed first).
    std::unique_ptr<std::atomic<int>[]> corePid_;

    // Declared last so the workers are destroyed (and joined) before anything they use.
    std::vector<std::unique_ptr<CpuWorker>> workers_;
};