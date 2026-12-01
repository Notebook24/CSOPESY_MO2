#include "util/Logger.h"

#include <iostream>

#include "util/TimeUtil.h"

Logger& Logger::instance() {
    static Logger l;
    return l;
}

void Logger::setFile(const std::string& path) {
    std::lock_guard<std::mutex> lk(m_);
    if (out_.is_open()) out_.close();
    out_.open(path, std::ios::app);
}

void Logger::setConsoleEcho(bool on) {
    std::lock_guard<std::mutex> lk(m_);
    echo_ = on;
}

void Logger::log(const std::string& level, const std::string& msg) {
    std::lock_guard<std::mutex> lk(m_);
    std::string line = "[" + TimeUtil::nowTimestamp() + "] [" + level + "] " + msg;
    if (out_.is_open()) out_ << line << "\n" << std::flush;
    if (echo_) std::cout << line << "\n";
}
