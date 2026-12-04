#include "console/console.h"

#include <cstdlib>
#include <iostream>

#include "console/ProcessSmi.h"

namespace {
const char* kPrompt = "root:\\> ";
const char* kConfigPath = "config.txt";
const char* kReportPath = "csopesy-log.txt";
}  // namespace

void Console::printBanner() const {
    std::cout << R"BANNER(
  ____  ____    ___   ____   _____  ____  __   __
 / ___|/ ___|  / _ \ |  _ \ | ____|/ ___| \ \ / /
| |    \___ \ | | | || |_) ||  _|  \___ \  \ V /
| |___  ___) || |_| ||  __/ | |___  ___) |  | |
 \____||____/  \___/ |_|    |_____||____/   |_|
)BANNER";
    std::cout << "---------------------------------------------------\n";
    std::cout << "Welcome to CSOPESY Emulator!\n\n";
    std::cout << "Developers:\n";
    std::cout << "  Bendol, Trisha\n";
    std::cout << "  Camato, Karl Kristoffer\n";
    std::cout << "  Malapitan, Ryan James\n";
    std::cout << "  Marcos, Alain Zuriel\n\n";
    std::cout << "Last updated: 12-04-2026\n";
    std::cout << "---------------------------------------------------\n";
    std::cout << "Type 'help' to see the available commands.\n";
}

void Console::clearScreen() const {
#ifdef _WIN32
    std::system("cls");
#else
    std::system("clear");
#endif
}

void Console::printHelp() const {
    std::cout << "Commands:\n"
              << "  initialize                                   read config.txt and start the emulator\n"
              << "  screen -s <name> <mem>                       create a process (random instructions) and open its screen\n"
              << "  screen -c <name> <mem> \"<instructions>\"      create a process with your own instructions\n"
              << "  screen -r <name>                             open a process screen\n"
              << "  screen -ls                                   CPU utilization and process list\n"
              << "  scheduler-start | scheduler-test             generate processes continuously\n"
              << "  scheduler-stop                               stop generating processes\n"
              << "  report-util                                  save the screen -ls report to csopesy-log.txt\n"
              << "  process-smi                                  summarized CPU/memory view\n"
              << "  vmstat [-f]                                  detailed memory/CPU counters (-f: frame table)\n"
              << "  clear                                        clear the screen\n"
              << "  exit                                         quit\n"
              << "<mem> is a power of 2 between 64 and 65536 bytes.\n";
}

int Console::run() {
    printBanner();

    std::string line;
    while (!exitRequested_) {
        std::cout << kPrompt << std::flush;
        if (!std::getline(std::cin, line)) break;  // end of input

        ParsedCommand cmd = CommandParser::parse(line);
        if (cmd.empty() || cmd.name[0] == '#') continue;  // blank line or comment (for scripts)

        handle(cmd);
    }

    mgr_.shutdown();
    return 0;
}

void Console::handle(const ParsedCommand& cmd) {
    if (cmd.name == "exit") {
        exitRequested_ = true;
        return;
    }

    // Nothing else is recognized until "initialize" has been run.
    if (!mgr_.isInitialized()) {
        if (cmd.name == "initialize") {
            cmdInitialize();
        } else {
            std::cout << "Please run 'initialize' first.\n";
        }
        return;
    }

    if (cmd.name == "initialize") {
        std::cout << "Already initialized.\n";
    } else if (cmd.name == "screen") {
        cmdScreen(cmd);
    } else if (cmd.name == "scheduler-start" || cmd.name == "scheduler-test" ||
               cmd.name == "scheduler_start" || cmd.name == "scheduler_test") {
        cmdSchedulerStart();
    } else if (cmd.name == "scheduler-stop" || cmd.name == "scheduler_stop") {
        cmdSchedulerStop();
    } else if (cmd.name == "report-util" || cmd.name == "report_util") {
        cmdReportUtil();
    } else if (cmd.name == "process-smi") {
        ProcessSmi::printSummary(mgr_, std::cout);
    } else if (cmd.name == "vmstat") {
        cmdVmstat(cmd);
    } else if (cmd.name == "clear") {
        clearScreen();
        printBanner();
    } else if (cmd.name == "help") {
        printHelp();
    } else {
        std::cout << "Unknown command: " << cmd.tokens[0] << " (type 'help')\n";
    }
}

void Console::cmdInitialize() {
    std::string error;
    if (!mgr_.initialize(kConfigPath, error)) {
        std::cout << "Initialization failed: " << error << "\n";
        return;
    }
    std::cout << "Initialized. " << mgr_.config().summary() << "\n";
}

void Console::cmdScreen(const ParsedCommand& cmd) {
    if (cmd.tokens.size() < 2) {
        std::cout << "Usage: screen -s <name> <mem> | screen -c <name> <mem> \"<instructions>\" | "
                     "screen -r <name> | screen -ls\n";
        return;
    }
    const std::string& opt = cmd.tokens[1];

    if (opt == "-ls") {
        std::cout << mgr_.utilizationReport();
        return;
    }

    if (opt == "-s") {
        if (cmd.tokens.size() != 4) {
            std::cout << "Usage: screen -s <process_name> <process_memory_size>\n";
            return;
        }
        const std::string& name = cmd.tokens[2];
        uint32_t mem = 0;
        if (!CommandParser::parseUInt(cmd.tokens[3], mem) || !ProcessGenerator::isValidMemSize(mem)) {
            std::cout << "invalid memory allocation\n";
            return;
        }
        std::shared_ptr<Process> p;
        ScreenManager::CreateStatus st = mgr_.createRandomProcess(name, mem, p);
        if (st == ScreenManager::CreateStatus::DuplicateName) {
            std::cout << "Process " << name << " already exists.\n";
            return;
        }
        if (st != ScreenManager::CreateStatus::Ok) {
            std::cout << "invalid memory allocation\n";
            return;
        }
        attachScreen(p);
        return;
    }

    if (opt == "-c") {
        if (cmd.tokens.size() < 4) {
            std::cout << "Usage: screen -c <process_name> [process_memory_size] \"<instructions>\"\n";
            return;
        }
        const std::string& name = cmd.tokens[2];
        uint32_t mem = 0;
        std::string rest;
        if (cmd.tokens[3][0] == '"') {
            // size omitted: use the configured per-process memory
            mem = mgr_.config().minMemPerProc;
            rest = CommandParser::restAfterTokens(cmd.raw, 3);
        } else {
            if (cmd.tokens.size() < 5) {
                std::cout << "invalid command\n";
                return;
            }
            if (!CommandParser::parseUInt(cmd.tokens[3], mem) ||
                !ProcessGenerator::isValidMemSize(mem)) {
                std::cout << "invalid memory allocation\n";
                return;
            }
            rest = CommandParser::restAfterTokens(cmd.raw, 4);
        }
        std::string instructions;
        if (!CommandParser::extractQuoted(rest, instructions)) {
            std::cout << "invalid command\n";
            return;
        }
        std::shared_ptr<Process> p;
        std::string error;
        ScreenManager::CreateStatus st = mgr_.createCustomProcess(name, mem, instructions, p, error);
        if (st == ScreenManager::CreateStatus::DuplicateName) {
            std::cout << "Process " << name << " already exists.\n";
        } else if (st == ScreenManager::CreateStatus::InvalidInstructions) {
            std::cout << "invalid command\n";
            if (!error.empty()) std::cout << "  (" << error << ")\n";
        } else if (st == ScreenManager::CreateStatus::InvalidMemory) {
            std::cout << "invalid memory allocation\n";
        } else {
            std::cout << "Process " << name << " created.\n";  // not attached: stay in the main menu
        }
        return;
    }

    if (opt == "-r") {
        if (cmd.tokens.size() != 3) {
            std::cout << "Usage: screen -r <process_name>\n";
            return;
        }
        const std::string& name = cmd.tokens[2];
        std::shared_ptr<Process> p = mgr_.find(name);
        if (!p || p->state() == ProcessState::Finished) {
            std::cout << "Process " << name << " not found.\n";
            return;
        }
        if (p->state() == ProcessState::Terminated) {
            std::cout << p->violationMessage() << "\n";
            return;
        }
        attachScreen(p);
        return;
    }

    std::cout << "Unknown screen option: " << opt << "\n";
}

void Console::attachScreen(const std::shared_ptr<Process>& p) {
    clearScreen();
    ProcessSmi::printProcessInfo(*p, std::cout);

    std::string line;
    while (true) {
        std::cout << p->name() << ":\\> " << std::flush;
        if (!std::getline(std::cin, line)) break;

        ParsedCommand c = CommandParser::parse(line);
        if (c.empty()) continue;
        if (c.name == "exit") break;
        if (c.name == "process-smi") {
            ProcessSmi::printProcessInfo(*p, std::cout);
        } else {
            std::cout << "Inside a process screen use 'process-smi' or 'exit'.\n";
        }
    }

    clearScreen();
    printBanner();
}

void Console::cmdSchedulerStart() {
    if (mgr_.startGenerator()) {
        std::cout << "Process generation started.\n";
    } else {
        std::cout << "Process generation is already running.\n";
    }
}

void Console::cmdSchedulerStop() {
    if (mgr_.stopGenerator()) {
        std::cout << "Process generation stopped.\n";
    } else {
        std::cout << "Process generation is not running.\n";
    }
}

void Console::cmdReportUtil() {
    if (mgr_.saveReport(kReportPath)) {
        std::cout << "Report saved to " << kReportPath << "\n";
    } else {
        std::cout << "Could not write " << kReportPath << "\n";
    }
}

void Console::cmdVmstat(const ParsedCommand& cmd) {
    bool frames = cmd.tokens.size() > 1 && cmd.tokens[1] == "-f";
    ProcessSmi::printVmstat(mgr_, std::cout, frames);
}