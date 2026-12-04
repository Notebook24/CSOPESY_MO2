// Basic tests: command parsing, instruction parsing, process execution with demand paging,
// schedulers, and CPU workers running processes end to end.
//
// Build & run (from the project root):
//   (all on ONE line)
//   g++ -std=c++17 -Wall -Wextra -Isrc -pthread tests/test_basic.cpp src/util/*.cpp src/config/*.cpp src/memory/*.cpp src/process/*.cpp src/scheduler/*.cpp src/console/CommandParser.cpp -o test_basic
//   ./test_basic        (Windows cmd: test_basic.exe)
// or with CMake:  cmake --build build --target test_basic
#include <chrono>
#include <cstdio>
#include <memory>
#include <string>
#include <thread>
#include <vector>

#include "config/Config.h"
#include "console/CommandParser.h"
#include "memory/MemoryManager.h"
#include "process/InstructionParser.h"
#include "process/Process.h"
#include "process/ProcessGenerator.h"
#include "scheduler/CpuClock.h"
#include "scheduler/CpuWorker.h"
#include "scheduler/FCFSScheduler.h"
#include "scheduler/RRScheduler.h"

static int g_pass = 0, g_fail = 0;
#define CHECK(cond)                                                                    \
    do {                                                                               \
        if (cond) { ++g_pass; }                                                        \
        else { ++g_fail; std::printf("  FAIL %s:%d  %s\n", __FILE__, __LINE__, #cond); } \
    } while (0)

static const char* STORE = "test-basic-backing-store.txt";

static bool contains(const std::vector<std::string>& lines, const std::string& needle) {
    for (const auto& l : lines)
        if (l.find(needle) != std::string::npos) return true;
    return false;
}

// Runs a process on "core -1" until it finishes or is terminated.
static StepResult runToEnd(Process& p, MemoryManager& mm) {
    StepResult r = StepResult::Continue;
    for (int i = 0; i < 100000; ++i) {
        r = p.step(mm);
        if (r == StepResult::Finished) break;
    }
    return r;
}

// ------------------------------------------------------------------ CommandParser

static void testCommandParser() {
    std::puts("[CommandParser]");
    ParsedCommand c = CommandParser::parse("  Screen -s p1 256  ");
    CHECK(c.name == "screen");
    CHECK(c.tokens.size() == 4);
    CHECK(c.raw == "Screen -s p1 256");
    CHECK(CommandParser::parse("   ").empty());

    std::string line = "screen -c p2 256 \"DECLARE a 1; SLEEP 1\"";
    std::string rest = CommandParser::restAfterTokens(line, 4);
    CHECK(rest == "\"DECLARE a 1; SLEEP 1\"");
    std::string inner;
    CHECK(CommandParser::extractQuoted(rest, inner) && inner == "DECLARE a 1; SLEEP 1");
    CHECK(!CommandParser::extractQuoted("abc", inner));
    CHECK(!CommandParser::extractQuoted("\"abc", inner));
    CHECK(CommandParser::restAfterTokens("screen -c", 4).empty());

    uint32_t v = 0;
    CHECK(CommandParser::parseUInt("256", v) && v == 256);
    CHECK(!CommandParser::parseUInt("", v));
    CHECK(!CommandParser::parseUInt("abc", v));
    CHECK(!CommandParser::parseUInt("-1", v));
    CHECK(!CommandParser::parseUInt("4294967296", v));
}

static void testMemSizeValidation() {
    std::puts("[Memory size validation]");
    CHECK(ProcessGenerator::isValidMemSize(64));
    CHECK(ProcessGenerator::isValidMemSize(256));
    CHECK(ProcessGenerator::isValidMemSize(65536));
    CHECK(!ProcessGenerator::isValidMemSize(0));
    CHECK(!ProcessGenerator::isValidMemSize(32));
    CHECK(!ProcessGenerator::isValidMemSize(100));
    CHECK(!ProcessGenerator::isValidMemSize(131072));
}

// ------------------------------------------------------------------ InstructionParser

static void testInstructionParser() {
    std::puts("[InstructionParser]");
    std::vector<std::shared_ptr<Instruction>> out;
    std::string err;

    // The example from the spec (as the console passes it: quotes still escaped)
    const char* spec =
        "DECLARE varA 10; DECLARE varB 5; ADD varA varA varB; WRITE 0x500 varA; "
        "READ varC 0x500; PRINT(\\\"Result: \\\" + varC)";
    CHECK(InstructionParser::parse(spec, out, err));
    CHECK(out.size() == 6);

    CHECK(!InstructionParser::parse("FOO 1", out, err) && err.find("unknown") != std::string::npos);
    CHECK(!InstructionParser::parse("", out, err));
    CHECK(!InstructionParser::parse("WRITE 500 1", out, err));          // address must be 0x...
    CHECK(!InstructionParser::parse("DECLARE 1x 5", out, err));         // bad variable name
    CHECK(!InstructionParser::parse("PRINT(\\\"no end)", out, err));

    // 1..50 instructions
    std::string fifty, fiftyOne;
    for (int i = 0; i < 50; ++i) fifty += "SLEEP 1;";
    fiftyOne = fifty + "SLEEP 1;";
    CHECK(InstructionParser::parse(fifty, out, err) && out.size() == 50);
    CHECK(!InstructionParser::parse(fiftyOne, out, err) && err.find("1 to 50") != std::string::npos);

    // FOR expands into its body repeated
    CHECK(InstructionParser::parse("FOR([PRINT(\\\"hi\\\")], 3)", out, err) && out.size() == 3);

    // toString round trip
    CHECK(InstructionParser::parse("WRITE 0x500 5", out, err));
    CHECK(out.size() == 1 && out[0]->toString() == "WRITE 0x500 5");
}

// ------------------------------------------------------------------ Process + memory

static std::shared_ptr<Process> makeProc(ProcessGenerator& gen, MemoryManager& mm,
                                         const std::string& name, uint32_t mem,
                                         const std::string& instr) {
    std::string err;
    auto p = gen.createFromString(name, mem, instr, err);
    if (p) mm.registerProcess(p->pid(), p->name(), p->memBytes());
    return p;
}

static void testProcessExecution() {
    std::puts("[Process execution]");
    Config cfg;
    ProcessGenerator gen(cfg);
    MemoryManager mm(1024, 64, "fifo", STORE);  // 16 frames

    // spec example: WRITE then READ back through memory, then PRINT
    auto p = makeProc(gen, mm, "spec", 2048,
                      "DECLARE varA 10; DECLARE varB 5; ADD varA varA varB; WRITE 0x500 varA; "
                      "READ varC 0x500; PRINT(\\\"Result: \\\" + varC)");
    CHECK(p != nullptr);
    CHECK(runToEnd(*p, mm) == StepResult::Finished);
    CHECK(p->state() == ProcessState::Finished);
    CHECK(contains(p->logs(), "Result: 15"));
    CHECK(!mm.isRegistered(p->pid()));  // memory released when the process ends

    // uninitialized memory reads as 0
    auto z = makeProc(gen, mm, "zero", 256, "READ a 0x80; PRINT(\\\"a=\\\" + a)");
    runToEnd(*z, mm);
    CHECK(contains(z->logs(), "a=0"));

    // access violation shuts the process down with the exact message from the spec
    auto bad = makeProc(gen, mm, "bad", 256, "WRITE 0xFFFF 5");
    CHECK(runToEnd(*bad, mm) == StepResult::Finished);
    CHECK(bad->state() == ProcessState::Terminated);
    CHECK(bad->hasViolation());
    std::string msg = bad->violationMessage();
    CHECK(msg.find("Process bad shut down due to memory access violation error") == 0);
    CHECK(msg.find("0xFFFF invalid.") != std::string::npos);

    // address exactly at the end of the space is a violation, last valid word is not
    auto edge = makeProc(gen, mm, "edge", 256, "WRITE 0xFE 1; WRITE 0x100 1");
    runToEnd(*edge, mm);
    CHECK(edge->state() == ProcessState::Terminated);

    // symbol table holds at most 32 variables; extra declarations are ignored, no crash
    std::string many;
    for (int i = 0; i < 33; ++i) many += "DECLARE v" + std::to_string(i) + " 1;";
    many += "PRINT(\\\"ok\\\")";
    auto sym = makeProc(gen, mm, "sym", 256, many);
    runToEnd(*sym, mm);
    CHECK(sym->state() == ProcessState::Finished);
    CHECK(sym->symbols().size() == 32 && sym->symbols().find("v32") == -1);

    // SUBTRACT clamps at 0, ADD clamps at 65535
    auto clamp = makeProc(gen, mm, "clamp", 256,
                          "SUBTRACT a 3 10; ADD b 65535 10; PRINT(\\\"a=\\\" + a); PRINT(\\\"b=\\\" + b)");
    runToEnd(*clamp, mm);
    CHECK(contains(clamp->logs(), "a=0") && contains(clamp->logs(), "b=65535"));

    // SLEEP blocks for its ticks, then the process continues
    auto sl = makeProc(gen, mm, "sleepy", 256, "SLEEP 2; PRINT(\\\"done\\\")");
    int blocked = 0;
    StepResult r = StepResult::Continue;
    for (int i = 0; i < 20 && r != StepResult::Finished; ++i) {
        r = sl->step(mm);
        if (r == StepResult::Blocked) ++blocked;
    }
    CHECK(r == StepResult::Finished && blocked == 3);
    CHECK(contains(sl->logs(), "done"));
}

// ------------------------------------------------------------------ Schedulers

static void testSchedulers() {
    std::puts("[Schedulers]");
    FCFSScheduler fcfs;
    CHECK(fcfs.getQuantum() == 0 && fcfs.getName() == "fcfs");
    CHECK(fcfs.getNextProcess() == nullptr);

    std::vector<std::shared_ptr<Instruction>> none;
    auto a = std::make_shared<Process>(9001, "a", 64, none);
    auto b = std::make_shared<Process>(9002, "b", 64, none);
    auto c = std::make_shared<Process>(9003, "c", 64, none);
    fcfs.addProcess(a);
    fcfs.addProcess(b);
    fcfs.addProcess(c);
    CHECK(fcfs.getQueueSize() == 3);
    CHECK(fcfs.getNextProcess() == a);
    CHECK(fcfs.getNextProcess() == b);
    CHECK(fcfs.getNextProcess() == c);
    CHECK(fcfs.isEmpty());

    RRScheduler rr(5);
    CHECK(rr.getQuantum() == 5 && rr.getName() == "rr");
    RRScheduler rr0(0);
    CHECK(rr0.getQuantum() == 1);  // 0 would mean "no limit", so it is forced to 1
}

// ------------------------------------------------------------------ Workers end to end

static void testWorkersEndToEnd() {
    std::puts("[CPU workers + paging end to end]");
    Config cfg;
    ProcessGenerator gen(cfg);
    MemoryManager mm(256, 64, "lru", STORE);  // only 4 frames for 6 processes -> lots of paging
    RRScheduler sched(3);
    CpuClock clock;

    std::vector<std::shared_ptr<Process>> procs;
    for (int i = 0; i < 6; ++i) {
        auto p = makeProc(gen, mm, "w" + std::to_string(i), 256,
                          "DECLARE a 1; WRITE 0x80 7; WRITE 0xC0 8; READ b 0x80; READ c 0xC0; "
                          "ADD d b c; SLEEP 1; PRINT(\\\"d=\\\" + d)");
        CHECK(p != nullptr);
        if (!p) return;
        sched.addProcess(p);
        procs.push_back(p);
    }

    std::vector<std::unique_ptr<CpuWorker>> workers;
    for (int i = 0; i < 3; ++i) {
        std::unique_ptr<CpuWorker> w(new CpuWorker(i, sched, clock, 0, 0));
        int core = i;
        w->setHooks(
            [core](std::shared_ptr<Process> p) { p->setCoreId(core); p->setState(ProcessState::Running); },
            [&mm](std::shared_ptr<Process> p) { return p->step(mm); },
            [](std::shared_ptr<Process> p) {
                p->setCoreId(-1);
                if (p->state() == ProcessState::Running) p->setState(ProcessState::Ready);
            });
        w->start();
        workers.push_back(std::move(w));
    }

    // wait up to 10 s for everything to finish
    bool allDone = false;
    for (int t = 0; t < 1000 && !allDone; ++t) {
        allDone = true;
        for (const auto& p : procs)
            if (p->state() != ProcessState::Finished) allDone = false;
        if (!allDone) std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
    for (auto& w : workers) w->stop();

    CHECK(allDone);
    for (const auto& p : procs) {
        CHECK(p->state() == ProcessState::Finished);
        CHECK(contains(p->logs(), "d=15"));  // data survived eviction to the backing store
        CHECK(p->coreId() == -1);
    }
    MemorySnapshot s = mm.snapshot();
    CHECK(s.usedFrames == 0);       // every process released its frames
    CHECK(s.pagesIn > 0 && s.pageFaults > 0);
    CHECK(s.pagesOut > 0);          // 6 processes could not fit in 4 frames
    CHECK(clock.getActiveTicks() >= 6 * 8);
}

int main() {
    testCommandParser();
    testMemSizeValidation();
    testInstructionParser();
    testProcessExecution();
    testSchedulers();
    testWorkersEndToEnd();
    std::remove(STORE);
    std::printf("\n%d passed, %d failed\n", g_pass, g_fail);
    return g_fail == 0 ? 0 : 1;
}