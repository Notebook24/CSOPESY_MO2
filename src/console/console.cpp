#include "console/console.h"

#include <algorithm>
#include <cctype>
#include <chrono>
#include <fstream>
#include <iostream>

#include "config/Config.h"
#include "process/Process.h"
#include "scheduler/FCFSScheduler.h"
#include "scheduler/RRScheduler.h"

namespace csopesy {

namespace {

// Real time of one CPU cycle in ms. batch-process-freq is multiplied by this.
const int kTickMs = 10;
// true  = screen -s / -c open the new process's screen right away (MO1 behaviour)
// false = just print "created" and stay in the main menu
const bool kAttachOnCreate = true;
const char* kReportFile = "csopesy-log.txt";

std::string trim(const std::string& s) {
    std::size_t b = 0, e = s.size();
    while (b < e && std::isspace(static_cast<unsigned char>(s[b]))) ++b;
    while (e > b && std::isspace(static_cast<unsigned char>(s[e - 1]))) --e;
    return s.substr(b, e - b);
}

}  // namespace

Console::Console() {}
Console::~Console() { shutdown(); }

void Console::run() {
    std::cout << "CSOPESY Multitasking OS Emulator\n"
              << "Type 'initialize' to begin, 'exit' to quit.\n";

    std::string line;
    while (true) {
        std::cout << (attached_ ? attached_->name() : std::string("root")) << ":\\> " << std::flush;
        if (!std::getline(std::cin, line)) break;

        if (attached_) {
            handleAttached(line);
            continue;
        }
        ParsedCommand cmd = parser_.parse(line);
        if (cmd.type == CommandType::Exit) break;
        handle(cmd);
    }
    shutdown();
}

void Console::handle(const ParsedCommand& cmd) {
    switch (cmd.type) {
        case CommandType::Empty:
        case CommandType::Exit:
            break;
        case CommandType::NotInitialized:
        case CommandType::Invalid:
            std::cout << cmd.error << "\n";
            break;
        case CommandType::Initialize:
            initialize();
            break;
        case CommandType::ScreenStart: {
            std::string err;
            auto p = screens_->createRandom(cmd.processName, cmd.memorySize, err);
            if (!p) { std::cout << err << "\n"; break; }
            if (kAttachOnCreate) attach(p);
            else std::cout << "Process " << p->name() << " created.\n";
            break;
        }
        case CommandType::ScreenCreate: {
            std::string err;
            auto p = screens_->createFromString(cmd.processName, cmd.memorySize, cmd.instructions, err);
            if (!p) { std::cout << err << "\n"; break; }
            if (kAttachOnCreate) attach(p);
            else std::cout << "Process " << p->name() << " created.\n";
            break;
        }
        case CommandType::ScreenResume: {
            std::string msg;
            auto p = screens_->resume(cmd.processName, msg);
            if (!p) std::cout << msg << "\n";
            else attach(p);
            break;
        }
        case CommandType::ScreenList:
            std::cout << screens_->renderList(coreView());
            break;
        case CommandType::SchedulerStart:
            startGenerator();
            break;
        case CommandType::SchedulerStop:
            stopGenerator(true);
            break;
        case CommandType::ReportUtil:
            writeReport();
            break;
        case CommandType::ProcessSmi:
            showProcessSmi();
            break;
        case CommandType::Vmstat:
            showVmstat();
            break;
        case CommandType::Clear:
            std::cout << "\033[2J\033[H";
            break;
    }
}

// ---------------------------------------------------------------- screens

void Console::attach(const std::shared_ptr<Process>& p) {
    attached_ = p;
    std::cout << screens_->renderProcessScreen(*p)
              << "Type 'process-smi' to refresh or 'exit' to return to the main menu.\n";
}

void Console::handleAttached(const std::string& rawLine) {
    const std::string line = trim(rawLine);
    if (line.empty()) return;
    if (line == "exit") {
        attached_.reset();
    } else if (line == "process-smi") {
        std::cout << screens_->renderProcessScreen(*attached_);
    } else {
        std::cout << "Unknown command. Use 'process-smi' or 'exit'.\n";
    }
}

// ------------------------------------------------------------- initialize

void Console::initialize() {
    if (parser_.isInitialized()) {
        std::cout << "Already initialized.\n";
        return;
    }
    Config& cfg = Config::get();
    std::string err;
    if (!cfg.load("config.txt", err)) {
        std::cout << err << "\n";
        return;
    }

    clock_ = std::make_unique<CpuClock>();
    if (cfg.scheduler == "rr") scheduler_.reset(new RRScheduler(cfg.quantumCycles));
    else scheduler_.reset(new FCFSScheduler());
    memory_ = std::make_unique<MemoryManager>(cfg);
    generator_ = std::make_unique<ProcessGenerator>(cfg);
    screens_ = std::make_unique<ScreenManager>(*memory_, *scheduler_, *generator_);

    onCore_.assign(cfg.numCpu, nullptr);
    for (uint32_t i = 0; i < cfg.numCpu; ++i) {
        int core = static_cast<int>(i);
        auto w = std::make_unique<CpuWorker>(core, *scheduler_, *clock_, cfg.delaysPerExec, kTickMs);
        w->setHooks(
            // assign: this process is now on this core
            [this, core](std::shared_ptr<Process> p) {
                p->setCoreId(core);
                std::lock_guard<std::mutex> lk(coreMutex_);
                onCore_[core] = p;
            },
            // step: one instruction (page faults are handled inside MemoryManager)
            [this](std::shared_ptr<Process> p) {
                StepResult r = p->step(*memory_);
                if (r == StepResult::Finished) screens_->markFinished(p->pid());
                return r;
            },
            // release: process left this core (finished, sleeping, preempted, shutdown)
            [this, core](std::shared_ptr<Process> p) {
                if (p->coreId() == core) p->setCoreId(-1);
                std::lock_guard<std::mutex> lk(coreMutex_);
                onCore_[core].reset();
            });
        workers_.push_back(std::move(w));
    }
    for (auto& w : workers_) w->start();
    startFlusher();

    parser_.setInitialized(true);
    std::cout << "Initialized: " << cfg.summary() << "\n";
}

void Console::shutdown() {
    stopGenerator(false);
    stopFlusher();
    for (auto& w : workers_) w->stop();
    workers_.clear();
    if (memory_) memory_->flushBackingStore();
}

// -------------------------------------------------------------- generator

void Console::startGenerator() {
    if (genRunning_) {
        std::cout << "Process generation is already running.\n";
        return;
    }
    const uint64_t periodMs = std::max<uint64_t>(1, Config::get().batchProcessFreq) * kTickMs;
    genRunning_ = true;
    genThread_ = std::thread([this, periodMs]() {
        while (genRunning_) {
            screens_->createGenerated();
            uint64_t waited = 0;
            while (genRunning_ && waited < periodMs) {  // sleep in slices so stop is quick
                uint64_t slice = std::min<uint64_t>(20, periodMs - waited);
                std::this_thread::sleep_for(std::chrono::milliseconds(slice));
                waited += slice;
            }
        }
    });
    std::cout << "Process generation started.\n";
}

void Console::stopGenerator(bool announce) {
    if (!genRunning_) {
        if (announce) std::cout << "Process generation is not running.\n";
        return;
    }
    genRunning_ = false;
    if (genThread_.joinable()) genThread_.join();
    if (announce) std::cout << "Process generation stopped.\n";
}

void Console::startFlusher() {
    flushRunning_ = true;
    flushThread_ = std::thread([this]() {
        while (flushRunning_) {
            for (int i = 0; i < 5 && flushRunning_; ++i)  // 5 x 50 ms = 250 ms
                std::this_thread::sleep_for(std::chrono::milliseconds(50));
            if (flushRunning_ && memory_) memory_->flushBackingStore();
        }
    });
}

void Console::stopFlusher() {
    flushRunning_ = false;
    if (flushThread_.joinable()) flushThread_.join();
}

// ------------------------------------------------------------ views/output

CoreView Console::coreView() const {
    std::lock_guard<std::mutex> lk(coreMutex_);
    return onCore_;
}

CpuView Console::cpuView() const {
    CoreView cores = coreView();
    CpuView v;
    v.numCpu = static_cast<uint32_t>(cores.size());
    for (const auto& c : cores)
        if (c) ++v.busyCores;
    v.idleTicks = clock_->getIdleTicks();
    v.activeTicks = clock_->getActiveTicks();
    v.totalTicks = clock_->getTotalTicks();
    screens_->countActive(cores, v.activeProcs, v.inactiveProcs);
    return v;
}

void Console::showProcessSmi() {
    memory_->flushBackingStore();
    std::cout << processSmiText(memory_->snapshot(), memory_->processInfo(), cpuView());
}

void Console::showVmstat() {
    memory_->flushBackingStore();
    std::cout << vmstatText(memory_->snapshot(), cpuView());
}

void Console::writeReport() {
    std::ofstream out(kReportFile, std::ios::trunc);
    if (!out) {
        std::cout << "Could not write " << kReportFile << "\n";
        return;
    }
    out << screens_->renderList(coreView());
    std::cout << "Report saved to " << kReportFile << "\n";
}

}  // namespace csopesy