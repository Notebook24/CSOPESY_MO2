// Dev1 unit tests: util, config, memory manager, demand paging, backing store.
// Build & run (from the project root):
//   g++ -std=c++17 -Wall -Wextra -Isrc -pthread tests/test_memory.cpp src/util/*.cpp src/config/*.cpp src/memory/*.cpp -o test_memory
//   ./test_memory
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <random>
#include <sstream>
#include <thread>
#include <vector>

#include "config/Config.h"
#include "memory/MemoryManager.h"
#include "util/HexUtil.h"
#include "util/TimeUtil.h"

static int g_pass = 0, g_fail = 0;
#define CHECK(cond)                                                              \
    do {                                                                         \
        if (cond) { ++g_pass; }                                                  \
        else { ++g_fail; std::printf("  FAIL %s:%d  %s\n", __FILE__, __LINE__, #cond); } \
    } while (0)

static const char* STORE = "test-backing-store.txt";

static void testHexAndTime() {
    std::puts("[HexUtil / TimeUtil]");
    uint32_t v = 0;
    CHECK(HexUtil::parseHex("0x500", v) && v == 0x500);
    CHECK(HexUtil::parseHex("0XfF", v) && v == 255);
    CHECK(HexUtil::parseHex("  0x1000 ", v) && v == 0x1000);
    CHECK(!HexUtil::parseHex("500", v));
    CHECK(!HexUtil::parseHex("0x", v));
    CHECK(!HexUtil::parseHex("0xZZ", v));
    CHECK(!HexUtil::parseHex("0x1FFFFFFFF", v));  // > 32 bits
    CHECK(HexUtil::toHex(0x500) == "0x500");
    CHECK(TimeUtil::nowHMS().size() == 8);
}

static void writeFile(const char* path, const std::string& text) {
    std::ofstream o(path);
    o << text;
}

static const char* GOOD_CFG =
    "num-cpu 4\nscheduler \"rr\"\nquantum-cycles 5\nbatch-process-freq 1\nmin-ins 100\n"
    "max-ins 200\ndelays-per-exec 0\nmax-overall-mem 16384\nmem-per-frame 16\n"
    "min-mem-per-proc 64\nmax-mem-per-proc 4096\n";

static void testConfig() {
    std::puts("[Config]");
    Config c;
    std::string err;
    writeFile("test-config.txt", GOOD_CFG);
    CHECK(!c.load("test-config.txt", err));  // mem-per-frame 16 is below 2^6
    writeFile("test-config.txt",
              "num-cpu 4\nscheduler \"rr\"\nquantum-cycles 5\nbatch-process-freq 1\nmin-ins 100\n"
              "max-ins 200\ndelays-per-exec 0\nmax-overall-mem 16384\nmem-per-frame 64\n"
              "min-mem-per-proc 64\nmax-mem-per-proc 4096\nreplacement-policy lru\r\n");
    CHECK(c.load("test-config.txt", err));
    CHECK(c.numCpu == 4 && c.scheduler == "rr" && c.quantumCycles == 5);
    CHECK(c.maxOverallMem == 16384 && c.memPerFrame == 64 && c.totalFrames() == 256);
    CHECK(c.replacementPolicy == "lru");

    Config bad;
    writeFile("test-config.txt", "num-cpu 4\n");
    CHECK(!bad.load("test-config.txt", err) && err.find("Missing") == 0);
    writeFile("test-config.txt",
              "num-cpu 4\nscheduler fcfs\nquantum-cycles 5\nbatch-process-freq 1\nmin-ins 100\n"
              "max-ins 200\ndelays-per-exec 0\nmax-overall-mem 1000\nmem-per-frame 64\n"
              "min-mem-per-proc 64\nmax-mem-per-proc 64\n");
    CHECK(!bad.load("test-config.txt", err));  // 1000 is not a power of 2
    CHECK(!bad.load("does-not-exist.txt", err));
    CHECK(!bad.isLoaded());
    std::remove("test-config.txt");
}

static void testBasicAccess() {
    std::puts("[Basic read/write + demand-zero]");
    MemoryManager mm(256, 64, "fifo", STORE);
    CHECK(mm.registerProcess(1, "p1", 1024));
    CHECK(!mm.registerProcess(1, "dup", 1024));
    CHECK(mm.snapshot().usedFrames == 0);  // nothing allocated at creation

    AccessResult r = mm.read(1, 0x100);
    CHECK(r.ok && r.value == 0 && r.pageFault);  // uninitialised -> 0, first touch faults
    r = mm.read(1, 0x100);
    CHECK(r.ok && !r.pageFault);

    CHECK(mm.write(1, 0x200, 42).ok);
    r = mm.read(1, 0x200);
    CHECK(r.ok && r.value == 42);
    CHECK(mm.write(1, 0x2A0, 0xFFFF).ok);
    CHECK(mm.read(1, 0x2A0).value == 0xFFFF);

    // violations
    CHECK(!mm.read(1, 1024).ok);
    CHECK(!mm.read(1, 1023).ok);  // 2nd byte falls outside
    CHECK(mm.read(1, 1022).ok);
    r = mm.write(1, 0xFFFFFFF0u, 1);
    CHECK(!r.ok && r.badAddress == 0xFFFFFFF0u);
    CHECK(!mm.read(99, 0).ok);  // unknown pid

    // access straddling a page boundary (frame = 64 bytes, address 63)
    CHECK(mm.write(1, 63, 0xBEEF).ok);
    CHECK(mm.read(1, 63).value == 0xBEEF);
}

static void testEvictionKeepsData() {
    std::puts("[Eviction + backing store]");
    MemoryManager mm(256, 64, "fifo", STORE);  // only 4 frames
    mm.registerProcess(1, "big", 1024);        // 16 pages
    for (uint32_t p = 0; p < 16; ++p) CHECK(mm.write(1, p * 64 + 10, static_cast<uint16_t>(1000 + p)).ok);
    for (uint32_t p = 0; p < 16; ++p) {
        AccessResult r = mm.read(1, p * 64 + 10);
        CHECK(r.ok && r.value == 1000 + p);  // data survived the round-trip to the backing store
    }
    MemorySnapshot s = mm.snapshot();
    CHECK(s.pagesOut > 0 && s.pagesIn >= 16 && s.usedFrames == 4 && s.freeFrames == 0);
    CHECK(s.pageFaults == s.pagesIn);

    mm.flushBackingStore();
    std::ifstream f(STORE);
    std::stringstream ss;
    ss << f.rdbuf();
    CHECK(ss.str().find("pid 1 page") != std::string::npos);
}

static void testPolicies() {
    std::puts("[FIFO vs LRU]");
    for (int lru = 0; lru < 2; ++lru) {
        MemoryManager mm(256, 64, lru ? "lru" : "fifo", STORE);
        mm.registerProcess(1, "p", 1024);
        for (uint32_t p = 0; p < 4; ++p) mm.write(1, p * 64, 1);  // fill all 4 frames
        mm.read(1, 0);                                             // touch page 0
        mm.write(1, 4 * 64, 1);                                    // force one eviction
        if (lru) { CHECK(mm.isResident(1, 0) && !mm.isResident(1, 1)); }
        else     { CHECK(!mm.isResident(1, 0) && mm.isResident(1, 1)); }
    }
}

static void testUnregisterAndInfo() {
    std::puts("[Unregister + process info]");
    MemoryManager mm(256, 64, "fifo", STORE);
    mm.registerProcess(1, "a", 128);
    mm.registerProcess(2, "b", 256);
    mm.write(1, 0, 7);
    mm.write(2, 0, 7);
    mm.write(2, 100, 7);
    auto info = mm.processInfo();
    CHECK(info.size() == 2 && info[0].pid == 1 && info[0].residentBytes == 64);
    CHECK(info[1].residentPages == 2 && info[1].totalPages == 4);
    CHECK(mm.snapshot().usedFrames == 3);
    mm.unregisterProcess(2);
    CHECK(mm.snapshot().usedFrames == 1 && !mm.isRegistered(2));
    CHECK(!mm.frameTable().empty());
    CHECK(formatMemoryLines(mm.snapshot()).find("total memory") != std::string::npos);
}

static void testThreads() {
    std::puts("[Multithreaded stress]");
    MemoryManager mm(256, 64, "lru", STORE);  // 4 frames shared by 4 threads
    std::vector<std::thread> ts;
    std::vector<int> bad(4, 0);
    for (int t = 0; t < 4; ++t) {
        ts.emplace_back([&, t]() {
            int pid = 100 + t;
            mm.registerProcess(pid, "t" + std::to_string(t), 512);
            std::vector<uint16_t> model(256, 0);  // even addresses only
            std::mt19937 rng(t + 1);
            for (int i = 0; i < 20000; ++i) {
                uint32_t idx = rng() % 256;
                if (rng() % 2) {
                    uint16_t v = static_cast<uint16_t>(rng());
                    if (!mm.write(pid, idx * 2, v).ok) ++bad[t];
                    model[idx] = v;
                } else {
                    AccessResult r = mm.read(pid, idx * 2);
                    if (!r.ok || r.value != model[idx]) ++bad[t];
                }
            }
        });
    }
    for (auto& th : ts) th.join();
    CHECK(bad[0] == 0 && bad[1] == 0 && bad[2] == 0 && bad[3] == 0);
    CHECK(mm.snapshot().usedFrames <= 4);
}

int main() {
    testHexAndTime();
    testConfig();
    testBasicAccess();
    testEvictionKeepsData();
    testPolicies();
    testUnregisterAndInfo();
    testThreads();
    std::remove(STORE);
    std::printf("\n%d passed, %d failed\n", g_pass, g_fail);
    return g_fail == 0 ? 0 : 1;
}
