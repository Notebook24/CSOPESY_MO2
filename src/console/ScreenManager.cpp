#include "console/ScreenManager.h"

#include <sstream>

#include "memory/MemoryManager.h"
#include "process/Process.h"
#include "process/ProcessGenerator.h"
#include "scheduler/Scheduler.h"
#include "util/TimeUtil.h"

namespace csopesy {

namespace {

bool isActive(const Process& p) {
    ProcessState s = p.state();
    return s != ProcessState::Finished && s != ProcessState::Terminated;
}

int coreOf(const CoreView& cores, const std::shared_ptr<Process>& p) {
    for (std::size_t i = 0; i < cores.size(); ++i)
        if (cores[i] == p) return static_cast<int>(i);
    return -1;
}

}  // namespace

ScreenManager::ScreenManager(MemoryManager& mem, Scheduler& sched, ProcessGenerator& gen)
    : mem_(mem), sched_(sched), gen_(gen) {}

std::shared_ptr<Process> ScreenManager::adopt(std::shared_ptr<Process> p, std::string& error) {
    std::lock_guard<std::mutex> lk(m_);
    for (const auto& q : procs_) {
        if (q->name() == p->name() && isActive(*q)) {
            error = "Process " + p->name() + " already exists.";
            return nullptr;
        }
    }
    // Page table only; frames are loaded on demand once the process runs.
    if (!mem_.registerProcess(p->pid(), p->name(), p->memBytes())) {
        error = "Could not register process memory.";
        return nullptr;
    }
    procs_.push_back(p);
    stamps_[p->pid()].created = TimeUtil::nowTimestamp();
    sched_.addProcess(p);
    return p;
}

std::shared_ptr<Process> ScreenManager::createRandom(const std::string& name, uint32_t memBytes,
                                                     std::string& error) {
    return adopt(gen_.createRandom(name, memBytes), error);
}

std::shared_ptr<Process> ScreenManager::createFromString(const std::string& name, uint32_t memBytes,
                                                         const std::string& instructions,
                                                         std::string& error) {
    std::string detail;
    std::shared_ptr<Process> p = gen_.createFromString(name, memBytes, instructions, detail);
    if (!p) {
        error = "invalid command: " + detail;
        return nullptr;
    }
    return adopt(p, error);
}

std::shared_ptr<Process> ScreenManager::createGenerated() {
    std::string ignored;
    return adopt(gen_.generate(), ignored);
}

std::shared_ptr<Process> ScreenManager::find(const std::string& name) const {
    std::lock_guard<std::mutex> lk(m_);
    for (auto it = procs_.rbegin(); it != procs_.rend(); ++it)
        if ((*it)->name() == name) return *it;
    return nullptr;
}

std::shared_ptr<Process> ScreenManager::resume(const std::string& name, std::string& message) {
    std::shared_ptr<Process> p = find(name);
    if (!p) {
        message = "Process " + name + " not found.";
        return nullptr;
    }
    if (p->hasViolation()) {
        message = p->violationMessage();
        return nullptr;
    }
    if (!isActive(*p)) {  // finished normally
        message = "Process " + name + " not found.";
        return nullptr;
    }
    return p;
}

void ScreenManager::markFinished(int pid) {
    std::lock_guard<std::mutex> lk(m_);
    Stamp& s = stamps_[pid];
    if (s.finished.empty()) s.finished = TimeUtil::nowTimestamp();
}

void ScreenManager::countActive(const CoreView& cores, std::size_t& active,
                                std::size_t& inactive) const {
    std::lock_guard<std::mutex> lk(m_);
    active = inactive = 0;
    for (const auto& p : procs_) {
        if (!isActive(*p)) continue;
        if (coreOf(cores, p) >= 0) ++active;
        else ++inactive;
    }
}

std::string ScreenManager::renderList(const CoreView& cores) const {
    std::lock_guard<std::mutex> lk(m_);
    std::ostringstream running, waiting, done;
    std::size_t used = 0;
    for (const auto& c : cores)
        if (c) ++used;

    for (const auto& p : procs_) {
        auto st = stamps_.find(p->pid());
        std::string head = p->name() + " (" + (st != stamps_.end() ? st->second.created : "?") + ")";
        std::string prog =
            std::to_string(p->instructionPointer()) + " / " + std::to_string(p->totalInstructions());
        ProcessState s = p->state();

        if (s == ProcessState::Finished) {
            done << head << "  Finished  " << prog << "\n";
        } else if (s == ProcessState::Terminated) {
            done << head << "  Terminated (memory access violation)  " << prog << "\n";
        } else {
            int core = coreOf(cores, p);
            if (core >= 0)
                running << head << "  Core: " << core << "  " << prog << "\n";
            else
                waiting << head << "  " << (s == ProcessState::Sleeping ? "Sleeping" : "Ready")
                        << "  " << prog << "\n";
        }
    }

    auto section = [](const std::string& body) { return body.empty() ? std::string("(none)\n") : body; };
    const unsigned util = cores.empty() ? 0u : static_cast<unsigned>(used * 100 / cores.size());

    std::ostringstream o;
    o << "CPU utilization: " << util << "%\n"
      << "Cores used: " << used << "\n"
      << "Cores available: " << (cores.size() - used) << "\n\n"
      << "--------------------------------------\n"
      << "Running processes:\n" << section(running.str())
      << "\nWaiting processes:\n" << section(waiting.str())
      << "\nFinished processes:\n" << section(done.str())
      << "--------------------------------------\n";
    return o.str();
}

std::string ScreenManager::renderProcessScreen(const Process& p) const {
    std::ostringstream o;
    o << "Process name: " << p.name() << "\n"
      << "ID: " << p.pid() << "\n"
      << "Logs:\n";
    for (const auto& line : p.logs()) o << line << "\n";
    o << "\nCurrent instruction line: " << p.instructionPointer() << "\n"
      << "Lines of code: " << p.totalInstructions() << "\n";
    if (p.hasViolation()) o << p.violationMessage() << "\n";
    else if (p.state() == ProcessState::Finished) o << "Finished!\n";
    return o.str();
}

}  // namespace csopesy