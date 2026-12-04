#include "console/ScreenManager.h"

#include <algorithm>
#include <chrono>
#include <exception>
#include <fstream>
#include <iomanip>
#include <sstream>

#include "scheduler/FCFSScheduler.h"
#include "scheduler/RRScheduler.h"
#include "util/TimeUtil.h"

ScreenManager::ScreenManager() = default;

ScreenManager::~ScreenManager() {
    shutdown();
}

bool ScreenManager::initialize(const std::string& configPath, std::string& error) {
    if (initialized_) return true;

    Config& cfg = Config::get();
    if (!cfg.load(configPath, error)) return false;
    cfg_ = &cfg;

    clock_.reset(new CpuClock());

    if (cfg.scheduler == "rr") {
        scheduler_.reset(new RRScheduler(cfg.quantumCycles));
    } else {
        scheduler_.reset(new FCFSScheduler());
    }

    try {
        memory_.reset(new MemoryManager(cfg));
    } catch (const std::exception& e) {
        error = e.what();
        return false;
    }

    generator_.reset(new ProcessGenerator(cfg));

    MemoryManager* mem = memory_.get();
    for (uint32_t i = 0; i < cfg.numCpu; ++i) {
        std::unique_ptr<CpuWorker> w(new CpuWorker(static_cast<int>(i), *scheduler_, *clock_,
                                                   cfg.delaysPerExec, TICK_MS));
        int core = static_cast<int>(i);
        w->setHooks(
            // assign: process lands on this core
            [core](std::shared_ptr<Process> p) {
                p->setCoreId(core);
                p->setState(ProcessState::Running);
            },
            // step: run exactly one instruction (page faults are handled inside mem->read/write)
            [mem](std::shared_ptr<Process> p) { return p->step(*mem); },
            // release: process leaves the core (finished, blocked or preempted)
            [](std::shared_ptr<Process> p) {
                p->setCoreId(-1);
                if (p->state() == ProcessState::Running) p->setState(ProcessState::Ready);
            });
        w->start();
        workers_.push_back(std::move(w));
    }

    initialized_ = true;
    return true;
}

void ScreenManager::shutdown() {
    stopGenerator();
    for (auto& w : workers_) w->stop();
    workers_.clear();
    if (memory_) memory_->flushBackingStore();
    initialized_ = false;
}

// ---------------------------------------------------------------- process creation

void ScreenManager::admit(const std::shared_ptr<Process>& p) {
    {
        std::lock_guard<std::mutex> lk(mtx_);
        memory_->registerProcess(p->pid(), p->name(), p->memBytes());  // page table only, no frames
        entries_.push_back(Entry{p, TimeUtil::nowTimestamp()});
    }
    scheduler_->addProcess(p);
}

ScreenManager::CreateStatus ScreenManager::createRandomProcess(const std::string& name,
                                                               uint32_t memBytes,
                                                               std::shared_ptr<Process>& out) {
    if (find(name)) return CreateStatus::DuplicateName;
    if (!ProcessGenerator::isValidMemSize(memBytes)) return CreateStatus::InvalidMemory;
    out = generator_->createRandom(name, memBytes);
    admit(out);
    return CreateStatus::Ok;
}

ScreenManager::CreateStatus ScreenManager::createCustomProcess(const std::string& name,
                                                               uint32_t memBytes,
                                                               const std::string& instructions,
                                                               std::shared_ptr<Process>& out,
                                                               std::string& error) {
    if (find(name)) return CreateStatus::DuplicateName;
    if (!ProcessGenerator::isValidMemSize(memBytes)) return CreateStatus::InvalidMemory;
    out = generator_->createFromString(name, memBytes, instructions, error);
    if (!out) return CreateStatus::InvalidInstructions;
    admit(out);
    return CreateStatus::Ok;
}

std::shared_ptr<Process> ScreenManager::find(const std::string& name) const {
    std::lock_guard<std::mutex> lk(mtx_);
    for (const auto& e : entries_)
        if (e.proc->name() == name) return e.proc;
    return nullptr;
}

std::vector<ScreenManager::Entry> ScreenManager::entries() const {
    std::lock_guard<std::mutex> lk(mtx_);
    return entries_;
}

// ---------------------------------------------------------------- scheduler-start / stop

bool ScreenManager::startGenerator() {
    if (genRunning_) return false;
    if (genThread_.joinable()) genThread_.join();
    genRunning_ = true;
    genThread_ = std::thread(&ScreenManager::generatorLoop, this);
    return true;
}

bool ScreenManager::stopGenerator() {
    bool wasRunning = genRunning_.exchange(false);
    if (genThread_.joinable()) genThread_.join();
    return wasRunning;
}

void ScreenManager::generatorLoop() {
    // batch-process-freq is in CPU cycles; one cycle = TICK_MS milliseconds.
    uint64_t periodMs = cfg_->batchProcessFreq * static_cast<uint64_t>(TICK_MS);
    auto next = std::chrono::steady_clock::now();

    while (genRunning_) {
        admit(generator_->generate());

        next += std::chrono::milliseconds(static_cast<long long>(periodMs));
        while (genRunning_ && std::chrono::steady_clock::now() < next) {
            std::this_thread::sleep_for(std::chrono::milliseconds(5));
        }
    }
}

// ---------------------------------------------------------------- stats

int ScreenManager::busyCores() const {
    int n = 0;
    for (const auto& w : workers_)
        if (w->isBusy()) ++n;
    return n;
}

void ScreenManager::countProcesses(int& active, int& inactive, int& finished,
                                   int& terminated) const {
    active = inactive = finished = terminated = 0;
    for (const auto& e : entries()) {
        switch (e.proc->state()) {
            case ProcessState::Running:    ++active; break;
            case ProcessState::Ready:
            case ProcessState::Sleeping:   ++inactive; break;
            case ProcessState::Finished:   ++finished; break;
            case ProcessState::Terminated: ++terminated; break;
        }
    }
}

std::string ScreenManager::utilizationReport() const {
    std::ostringstream o;
    int total = numCores();
    int busy = busyCores();
    int util = total > 0 ? busy * 100 / total : 0;

    o << "CPU utilization: " << util << "%\n";
    o << "Cores used: " << busy << "\n";
    o << "Cores available: " << (total - busy) << "\n\n";
    o << "--------------------------------------\n";

    std::vector<Entry> list = entries();
    auto progress = [](const Process& p) {
        return std::to_string(p.instructionPointer()) + " / " +
               std::to_string(p.totalInstructions());
    };

    o << "Running processes:\n";
    for (const auto& e : list) {
        const Process& p = *e.proc;
        if (p.state() == ProcessState::Running && p.coreId() >= 0) {
            o << std::left << std::setw(14) << p.name() << " (" << e.created << ")   Core: "
              << p.coreId() << "   " << progress(p) << "\n";
        }
    }

    o << "\nWaiting processes:\n";
    for (const auto& e : list) {
        const Process& p = *e.proc;
        ProcessState s = p.state();
        bool waiting = (s == ProcessState::Ready || s == ProcessState::Sleeping ||
                        (s == ProcessState::Running && p.coreId() < 0));
        if (waiting) {
            o << std::left << std::setw(14) << p.name() << " (" << e.created << ")   "
              << (s == ProcessState::Sleeping ? "Sleeping" : "Ready") << "   " << progress(p)
              << "\n";
        }
    }

    o << "\nFinished processes:\n";
    for (const auto& e : list) {
        const Process& p = *e.proc;
        if (p.state() == ProcessState::Finished) {
            o << std::left << std::setw(14) << p.name() << " (" << e.created << ")   Finished   "
              << progress(p) << "\n";
        } else if (p.state() == ProcessState::Terminated) {
            o << std::left << std::setw(14) << p.name() << " (" << e.created
              << ")   Terminated (memory access violation)   " << progress(p) << "\n";
        }
    }
    o << "--------------------------------------\n";
    return o.str();
}

bool ScreenManager::saveReport(const std::string& path) const {
    std::ofstream out(path, std::ios::trunc);
    if (!out) return false;
    out << utilizationReport();
    return true;
}