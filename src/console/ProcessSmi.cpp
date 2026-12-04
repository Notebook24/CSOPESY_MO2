#include "console/ProcessSmi.h"

#include <algorithm>
#include <iomanip>
#include <ostream>

#include "memory/MemoryStats.h"

namespace {

const char* stateName(ProcessState s) {
    switch (s) {
        case ProcessState::Ready:      return "Ready";
        case ProcessState::Running:    return "Running";
        case ProcessState::Sleeping:   return "Sleeping";
        case ProcessState::Finished:   return "Finished";
        case ProcessState::Terminated: return "Terminated";
    }
    return "?";
}

const char* kLine = "---------------------------------------------------------\n";
const char* kDouble = "=========================================================\n";

}  // namespace

void ProcessSmi::printSummary(ScreenManager& mgr, std::ostream& os) {
    MemoryManager& mem = mgr.memory();
    mem.flushBackingStore();  // keep csopesy-backing-store.txt current

    MemorySnapshot s = mem.snapshot();
    int total = mgr.numCores();
    int busy = mgr.busyCores();
    int cpuUtil = total > 0 ? busy * 100 / total : 0;
    int memUtil = s.totalBytes > 0 ? static_cast<int>(s.usedBytes * 100 / s.totalBytes) : 0;

    os << kLine;
    os << "| PROCESS-SMI V01.00        Driver Version: 01.00       |\n";
    os << kLine;
    os << "CPU-Util: " << cpuUtil << "%\n";
    os << "Memory Usage: " << s.usedBytes << "B / " << s.totalBytes << "B\n";
    os << "Memory Util: " << memUtil << "%\n";
    os << "Pages paged in: " << s.pagesIn << "\n";
    os << "Pages paged out: " << s.pagesOut << "\n\n";
    os << kDouble;
    os << "Running processes and memory usage:\n";
    os << kLine;

    std::vector<ProcessMemInfo> procs = mem.processInfo();
    // Processes that currently hold frames in RAM come first (original pid order is kept).
    std::stable_partition(procs.begin(), procs.end(),
                          [](const ProcessMemInfo& p) { return p.residentPages > 0; });
    if (procs.empty()) {
        os << "(no active processes)\n";
    }

    // With continuous process generation the list can be hundreds of lines long,
    // so only the first few are printed.
    const size_t kMaxShown = 15;
    size_t shown = 0;
    for (const auto& p : procs) {
        if (shown++ >= kMaxShown) break;
        os << std::left << std::setw(16) << p.name << std::right << std::setw(8)
           << p.residentBytes << "B in RAM  /" << std::setw(8) << p.virtualBytes
           << "B allocated  (" << p.residentPages << "/" << p.totalPages << " pages)\n";
    }
    if (procs.size() > kMaxShown)
        os << "... and " << (procs.size() - kMaxShown) << " more processes\n";
    os << kLine;
}

void ProcessSmi::printVmstat(ScreenManager& mgr, std::ostream& os, bool showFrames) {
    MemoryManager& mem = mgr.memory();
    mem.flushBackingStore();

    MemorySnapshot s = mem.snapshot();
    CpuClock& clk = mgr.clock();

    int active, inactive, finished, terminated;
    mgr.countProcesses(active, inactive, finished, terminated);

    auto line = [&](uint64_t v, const char* label) {
        os << std::right << std::setw(14) << v << " " << label << "\n";
    };

    line(s.totalBytes, "bytes total memory");
    line(s.usedBytes, "bytes used memory");
    line(s.freeBytes, "bytes free memory");
    line(clk.getIdleTicks(), "idle cpu ticks");
    line(clk.getActiveTicks(), "active cpu ticks");
    line(clk.getTotalTicks(), "total cpu ticks");
    line(s.pagesIn, "num paged in");
    line(s.pagesOut, "num paged out");
    line(s.pageFaults, "page faults");
    line(s.totalFrames, "total frames");
    line(s.usedFrames, "used frames");
    line(s.freeFrames, "free frames");
    line(static_cast<uint64_t>(active), "active processes");
    line(static_cast<uint64_t>(inactive), "inactive processes (ready/sleeping)");
    line(static_cast<uint64_t>(finished), "finished processes");
    line(static_cast<uint64_t>(terminated), "terminated processes (access violation)");
    os << "  replacement policy: " << mem.policyName() << ", frame size: " << mem.frameSize()
       << "B, backing store: " << mem.backingStorePath() << "\n";

    if (showFrames) {
        os << "\nFrame table:\n" << mem.frameTable();
    }
}

void ProcessSmi::printProcessInfo(const Process& p, std::ostream& os) {
    os << "Process name: " << p.name() << "\n";
    os << "ID: " << p.pid() << "\n";
    os << "Memory allocated: " << p.memBytes() << " bytes\n";
    os << "Status: " << stateName(p.state());
    if (p.state() == ProcessState::Running && p.coreId() >= 0) os << " (core " << p.coreId() << ")";
    os << "\n";

    os << "Logs:\n";
    std::vector<std::string> logs = p.logs();
    if (logs.empty()) os << "  (none yet)\n";
    for (const auto& l : logs) os << "  " << l << "\n";

    os << "Current instruction line: " << p.instructionPointer() << "\n";
    os << "Lines of code: " << p.totalInstructions() << "\n";

    if (p.state() == ProcessState::Finished) {
        os << "Finished!\n";
    } else if (p.state() == ProcessState::Terminated) {
        os << p.violationMessage() << "\n";
    }
}