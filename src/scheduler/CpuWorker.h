#pragma once

#include <atomic>
#include <cstdint>
#include <functional>
#include <memory>
#include <thread>

#include "CpuClock.h"
#include "Scheduler.h"

class Process;

// What happened after running one instruction.
enum class StepResult {
    Continue, // process is still running normally
    Blocked,  // cannot continue now (e.g. SLEEP): put it back in the queue
    Finished  // process is done OR was shut down (e.g. memory access violation):
              // do NOT put it back in the queue
};

// One CpuWorker = one CPU core = one thread.
//
// The worker does not call Process or DemandPager directly. Whoever creates
// the workers passes in two small functions:
//
//   assignHook: called every time a process is assigned to this core.
//               Memory allocation / page-in setup (Dev1's pager) goes here.
//               It can be called again for the same process after a
//               preemption, so it must be safe to call more than once.
//   stepHook:   runs ONE instruction of the process and returns a StepResult.
//               The page fault loop (retry until a valid frame is found, then
//               restart the instruction) lives inside it, as the spec says an
//               instruction only runs once its page is valid.
class CpuWorker {
public:
    typedef std::function<void(std::shared_ptr<Process>)> AssignHook;
    typedef std::function<StepResult(std::shared_ptr<Process>)> StepHook;

    // delayPerExecCycles: config "delays-per-exec", in CPU cycles ([0, 2^32]).
    // tickMs: real time one CPU cycle takes (0 = as fast as possible).
    CpuWorker(int coreId, Scheduler& scheduler, CpuClock& clock,
              uint64_t delayPerExecCycles, int tickMs = 1);
    ~CpuWorker();

    // Not copyable (owns a thread). Keep workers in a vector of unique_ptr.
    CpuWorker(const CpuWorker&) = delete;
    CpuWorker& operator=(const CpuWorker&) = delete;

    void setHooks(AssignHook assign, StepHook step);

    void start();
    void stop();

    int getCoreId() const;
    bool isBusy() const; // true while a process is on this core

private:
    void run();       // the thread's main loop
    void waitOneTick(); // sleeps for one CPU cycle

    int coreId;
    Scheduler& scheduler;
    CpuClock& clock;
    uint64_t delayPerExecCycles;
    int tickMs;

    AssignHook assignHook;
    StepHook stepHook;

    std::thread workerThread;
    std::atomic<bool> running;
    std::atomic<bool> busy;
};
