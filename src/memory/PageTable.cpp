#include "memory/PageTable.h"

uint32_t PageTable::residentPages() const {
    uint32_t n = 0;
    for (const auto& e : entries_)
        if (e.valid) ++n;
    return n;
}
