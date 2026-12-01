#include "console/ProcessSmi.h"

#include <iomanip>
#include <sstream>

namespace csopesy {

std::string processSmiText(const MemorySnapshot& mem, const std::vector<ProcessMemInfo>& procs,
                           const CpuView& cpu) {
    std::ostringstream o;
    const unsigned cpuUtil = cpu.numCpu ? (cpu.busyCores * 100u) / cpu.numCpu : 0u;
    const unsigned memUtil =
        mem.totalBytes ? static_cast<unsigned>((mem.usedBytes * 100u) / mem.totalBytes) : 0u;
    const std::string dash(62, '-'), eq(62, '=');

    o << dash << "\n"
      << "| PROCESS-SMI V01.00\n"
      << dash << "\n"
      << "CPU-Util: " << cpuUtil << "%  (" << cpu.busyCores << "/" << cpu.numCpu << " cores busy)\n"
      << "Memory Usage: " << mem.usedBytes << "B / " << mem.totalBytes << "B\n"
      << "Memory Util: " << memUtil << "%\n"
      << eq << "\n"
      << "Running processes and memory usage:\n"
      << dash << "\n";

    if (procs.empty()) {
        o << "  (no active processes)\n";
    } else {
        o << "  " << std::left << std::setw(6) << "PID" << std::setw(20) << "Name" << std::right
          << std::setw(12) << "Resident" << std::setw(12) << "Virtual" << "\n";
        for (const auto& p : procs) {
            o << "  " << std::left << std::setw(6) << p.pid << std::setw(20) << p.name << std::right
              << std::setw(12) << (std::to_string(p.residentBytes) + "B") << std::setw(12)
              << (std::to_string(p.virtualBytes) + "B") << "\n";
        }
    }
    o << dash << "\n";
    return o.str();
}

std::string vmstatText(const MemorySnapshot& mem, const CpuView& cpu) {
    std::ostringstream o;
    o << formatMemoryLines(mem);  // memory + paging lines (Dev1)
    auto line = [&](uint64_t v, const char* label) {
        o << std::setw(12) << v << " " << label << "\n";
    };
    line(cpu.idleTicks, "idle cpu ticks");
    line(cpu.activeTicks, "active cpu ticks");
    line(cpu.totalTicks, "total cpu ticks");
    line(cpu.activeProcs, "active processes");
    line(cpu.inactiveProcs, "inactive processes");
    return o.str();
}

}  // namespace csopesy