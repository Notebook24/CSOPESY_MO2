#pragma once
#include <iosfwd>

#include "console/ScreenManager.h"

// Printing for the memory/CPU debugging commands.
class ProcessSmi {
public:
    // Main menu "process-smi": summarized CPU + memory view and per-process memory.
    static void printSummary(ScreenManager& mgr, std::ostream& os);

    // Main menu "vmstat": detailed memory, page and CPU tick counters.
    // showFrames = true ("vmstat -f") also prints the frame table.
    static void printVmstat(ScreenManager& mgr, std::ostream& os, bool showFrames = false);

    // Inside a process screen: "process-smi" for that one process.
    static void printProcessInfo(const Process& p, std::ostream& os);
};