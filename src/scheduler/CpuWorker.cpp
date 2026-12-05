#include "CpuWorker.h"

#include <chrono>

CpuWorker::CpuWorker(int coreId, Scheduler& scheduler, CpuClock& clock,
                     uint64_t delayPerExecCycles, int tickMs)
    : coreId(coreId),
      scheduler(scheduler),
      clock(clock),
      delayPerExecCycles(delayPerExecCycles),
      tickMs(tickMs),
      running(false),
      busy(false) {}

CpuWorker::~CpuWorker() {
    stop();
}

void CpuWorker::setHooks(AssignHook assign, StepHook step, ReleaseHook release) {
    assignHook = assign;
    stepHook = step;
    releaseHook = release;
}

void CpuWorker::start() {
    if (running) {
        return;
    }
    running = true;
    workerThread = std::thread(&CpuWorker::run, this);
}

void CpuWorker::stop() {
    running = false;
    if (workerThread.joinable()) {
        workerThread.join();
    }
}

int CpuWorker::getCoreId() const {
    return coreId;
}

bool CpuWorker::isBusy() const {
    return busy;
}

void CpuWorker::waitOneTick() {
    if (tickMs > 0) {
        std::this_thread::sleep_for(std::chrono::milliseconds(tickMs));
    }
}

void CpuWorker::run() {
    while (running) {
        std::shared_ptr<Process> process = scheduler.getNextProcess();

        // Nothing to run: this core idles for one tick.
        if (process == nullptr) {
            clock.recordIdleTick();
            // Sleep at least 1 ms so an idle core doesn't spin at 100% CPU.
            int idleSleep = (tickMs > 0) ? tickMs : 1;
            std::this_thread::sleep_for(std::chrono::milliseconds(idleSleep));
            continue;
        }

        busy = true;

        // A process was assigned to this core: let the pager get it ready.
        if (assignHook) {
            assignHook(process);
        }

        uint64_t quantum = scheduler.getQuantum(); // 0 for FCFS (no limit)
        uint64_t cyclesUsed = 0;
        bool requeue = false;

        while (running) {
            // 1 cycle: run one instruction.
            StepResult result = stepHook ? stepHook(process) : StepResult::Finished;

            if (result == StepResult::Stalled) {
                // Memory deadlock: nothing useful happened, so this is an idle tick.
                clock.recordIdleTick();
                waitOneTick();
                requeue = true;
                break;
            }

            clock.recordActiveTick();
            cyclesUsed++;
            waitOneTick();

            if (result == StepResult::Finished) {
                // Done or shut down. Do not put back in the queue.
                break;
            }

            if (result == StepResult::Blocked) {
                // Can't continue right now, go to the back of the queue.
                requeue = true;
                break;
            }

            // delays-per-exec: busy-waiting. The process stays on the core
            // and these cycles are spent doing nothing useful.
            for (uint64_t i = 0; i < delayPerExecCycles && running; i++) {
                clock.recordActiveTick();
                cyclesUsed++;
                waitOneTick();
            }

            // Round Robin: quantum used up, go to the back of the queue.
            if (quantum > 0 && cyclesUsed >= quantum) {
                requeue = true;
                break;
            }
        }

        // Release first, requeue second: once the process is back in the queue another
        // core may grab it immediately, so its state must already be settled.
        if (releaseHook) {
            releaseHook(process);
        }
        if (requeue) {
            scheduler.addProcess(process);
        }

        busy = false;
    }
}