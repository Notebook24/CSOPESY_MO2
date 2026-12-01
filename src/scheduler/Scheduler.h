#pragma once

#include <cstdint>
#include <memory>
#include <mutex>
#include <queue>
#include <string>

// Process is owned by Dev3 (src/process/). We only pass pointers around here,
// so a forward declaration is enough and we don't need Process.h.
class Process;

// Base class: holds the ready queue. FCFS and RR only differ in getQuantum().
class Scheduler {
public:
    virtual ~Scheduler() {}

    // Put a process at the back of the ready queue.
    void addProcess(std::shared_ptr<Process> process);

    // Take the process at the front of the queue.
    // Returns nullptr if the queue is empty (never blocks).
    std::shared_ptr<Process> getNextProcess();

    bool isEmpty();
    int getQueueSize();

    // How many instructions a process may run before going back to the queue.
    // 0 means "no limit, run until finished" (FCFS).
    virtual uint64_t getQuantum() const = 0;

    virtual std::string getName() const = 0;

protected:
    std::queue<std::shared_ptr<Process>> readyQueue;
    std::mutex queueMutex;
};
