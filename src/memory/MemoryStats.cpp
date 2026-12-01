#include "memory/MemoryStats.h"

#include <iomanip>
#include <sstream>

std::string formatMemoryLines(const MemorySnapshot& s) {
    std::ostringstream o;
    auto line = [&](uint64_t v, const char* label) {
        o << std::setw(12) << v << " " << label << "\n";
    };
    line(s.totalBytes, "bytes total memory");
    line(s.usedBytes, "bytes used memory");
    line(s.freeBytes, "bytes free memory");
    line(s.totalFrames, "total frames");
    line(s.usedFrames, "used frames");
    line(s.freeFrames, "free frames");
    line(s.pagesIn, "pages paged in");
    line(s.pagesOut, "pages paged out");
    line(s.pageFaults, "page faults");
    return o.str();
}
