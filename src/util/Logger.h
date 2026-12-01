#pragma once
#include <fstream>
#include <mutex>
#include <string>

// Thread-safe file logger (CPU worker threads can log concurrently).
class Logger {
public:
    static Logger& instance();

    void setFile(const std::string& path);  // opens (appends) the log file
    void setConsoleEcho(bool on);           // also print to stdout

    void log(const std::string& level, const std::string& msg);
    void info(const std::string& msg) { log("INFO", msg); }
    void error(const std::string& msg) { log("ERROR", msg); }

private:
    Logger() = default;
    std::mutex m_;
    std::ofstream out_;
    bool echo_ = false;
};
