// Temporary console loop: only exercises CommandParser.
#include <iostream>
#include <string>

#include "console/CommandParser.h"

using csopesy::CommandType;

int main() {
    csopesy::CommandParser parser;
    std::string line;

    std::cout << "CSOPESY Multitasking OS Emulator\n"
              << "Type 'initialize' to begin, 'exit' to quit.\n";

    while (true) {
        std::cout << "root:\\> " << std::flush;
        if (!std::getline(std::cin, line)) break;

        csopesy::ParsedCommand cmd = parser.parse(line);
        switch (cmd.type) {
            case CommandType::Empty: break;
            case CommandType::NotInitialized:
            case CommandType::Invalid:
                std::cout << cmd.error << "\n";
                break;
            case CommandType::Initialize:
                // TODO: Config::load("config.txt"); init memory + scheduler
                parser.setInitialized(true);
                std::cout << "Initialized.\n";
                break;
            case CommandType::ScreenStart:
                // TODO: create Process(name, mem) with random instructions, add to scheduler
                std::cout << "[stub] screen -s " << cmd.processName << " " << cmd.memorySize << "\n";
                break;
            case CommandType::ScreenCreate:
                // TODO: InstructionParser -> Process -> scheduler
                std::cout << "[stub] screen -c " << cmd.processName << " " << cmd.memorySize
                          << " \"" << cmd.instructions << "\"\n";
                break;
            case CommandType::ScreenResume:
                std::cout << "[stub] screen -r " << cmd.processName << "\n";
                break;
            case CommandType::ScreenList:
                std::cout << "[stub] screen -ls\n";
                break;
            case CommandType::SchedulerStart:
                std::cout << "[stub] scheduler-start\n";
                break;
            case CommandType::SchedulerStop:
                std::cout << "[stub] scheduler-stop\n";
                break;
            case CommandType::ReportUtil:
                std::cout << "[stub] report-util\n";
                break;
            case CommandType::ProcessSmi:
                std::cout << "[stub] process-smi\n";
                break;
            case CommandType::Vmstat:
                std::cout << "[stub] vmstat\n";
                break;
            case CommandType::Clear:
                std::cout << "\033[2J\033[H";
                break;
            case CommandType::Exit:
                return 0;
        }
    }
    return 0;
}