#pragma once
#include <memory>
#include <string>

#include "console/CommandParser.h"
#include "console/ScreenManager.h"

// The interactive "root:\>" shell.
class Console {
public:
    Console() = default;

    // Runs until the user types "exit" (or input ends). Returns the exit code.
    int run();

private:
    void printBanner() const;
    void clearScreen() const;
    void printHelp() const;

    void handle(const ParsedCommand& cmd);
    void cmdInitialize();
    void cmdScreen(const ParsedCommand& cmd);
    void cmdSchedulerStart();
    void cmdSchedulerStop();
    void cmdReportUtil();
    void cmdVmstat(const ParsedCommand& cmd);

    // Process screen opened by "screen -s" / "screen -r".
    void attachScreen(const std::shared_ptr<Process>& p);

    ScreenManager mgr_;
    bool exitRequested_ = false;
};