#include "Scheduler.h"

void Scheduler::addProcess(std::shared_ptr<Process> process) {
    std::lock_guard<std::mutex> lock(queueMutex);
    readyQueue.push(process);
}

std::shared_ptr<Process> Scheduler::getNextProcess() {
    std::lock_guard<std::mutex> lock(queueMutex);
    if (readyQueue.empty()) {
        return nullptr;
    }
    std::shared_ptr<Process> next = readyQueue.front();
    readyQueue.pop();
    return next;
}

bool Scheduler::isEmpty() {
    std::lock_guard<std::mutex> lock(queueMutex);
    return readyQueue.empty();
}

int Scheduler::getQueueSize() {
    std::lock_guard<std::mutex> lock(queueMutex);
    return static_cast<int>(readyQueue.size());
}
