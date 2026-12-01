#pragma once
#include <atomic>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include "console/CommandParser.h"
#include "console/ProcessSmi.h"
#include "console/ScreenManager.h"
#include "memory/MemoryManager.h"
#include "process/ProcessGenerator.h"
#include "scheduler/CpuClock.h"
#include "scheduler/CpuWorker.h"
#include "scheduler/Scheduler.h"

namespace csopesy {

// Owns the whole emulator: config, memory, scheduler, CPU workers, process list.
class Console {
public:
    Console();
    ~Console();

    void run();  // main loop; returns on "exit" / EOF

private:
    void handle(const ParsedCommand& cmd);
    void handleAttached(const std::string& line);
    void attach(const std::shared_ptr<Process>& p);

    void initialize();
    void shutdown();
    void startGenerator();
    void stopGenerator(bool announce);
    void startFlusher();
    void stopFlusher();

    CoreView coreView() const;
    CpuView cpuView() const;
    void showProcessSmi();
    void showVmstat();
    void writeReport();

    CommandParser parser_;

    // Declaration order = construction order; workers are destroyed first.
    std::unique_ptr<CpuClock> clock_;
    std::unique_ptr<Scheduler> scheduler_;
    std::unique_ptr<MemoryManager> memory_;
    std::unique_ptr<ProcessGenerator> generator_;
    std::unique_ptr<ScreenManager> screens_;
    std::vector<std::unique_ptr<CpuWorker>> workers_;

    mutable std::mutex coreMutex_;
    std::vector<std::shared_ptr<Process>> onCore_;  // process on each core (nullptr = idle)

    std::thread genThread_;
    std::atomic<bool> genRunning_{false};

    // Keeps csopesy-backing-store.txt fresh even when no evictions are happening.
    std::thread flushThread_;
    std::atomic<bool> flushRunning_{false};

    std::shared_ptr<Process> attached_;  // process whose screen is open, if any
};

}  // namespace csopesy