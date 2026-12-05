#include "config/Config.h"

#include <algorithm>
#include <cctype>
#include <fstream>
#include <map>
#include <sstream>
#include <vector>

namespace {

std::string trim(const std::string& s) {
    size_t b = 0, e = s.size();
    while (b < e && std::isspace(static_cast<unsigned char>(s[b]))) ++b;
    while (e > b && std::isspace(static_cast<unsigned char>(s[e - 1]))) --e;
    return s.substr(b, e - b);
}

std::string stripQuotes(std::string s) {
    if (s.size() >= 2 && s.front() == '"' && s.back() == '"') s = s.substr(1, s.size() - 2);
    return s;
}

std::string lower(std::string s) {
    std::transform(s.begin(), s.end(), s.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return s;
}

bool parseU64(const std::string& s, uint64_t& out) {
    if (s.empty()) return false;
    for (char c : s)
        if (!std::isdigit(static_cast<unsigned char>(c))) return false;
    try {
        out = std::stoull(s);
    } catch (...) {
        return false;
    }
    return true;
}

bool isPow2(uint64_t x) { return x != 0 && (x & (x - 1)) == 0; }

const uint64_t TWO32 = 4294967296ULL;

}  // namespace

Config& Config::get() {
    static Config c;
    return c;
}

bool Config::load(const std::string& path, std::string& error) {
    std::ifstream in(path);
    if (!in) {
        error = "Cannot open " + path;
        return false;
    }

    std::map<std::string, std::string> kv;
    std::string line;
    while (std::getline(in, line)) {
        line = trim(line);
        if (line.empty() || line[0] == '#') continue;
        std::istringstream ss(line);
        std::string key, rest;
        ss >> key;
        std::getline(ss, rest);
        kv[lower(key)] = stripQuotes(trim(rest));
    }

    // The practice tests spell it "delay-per-exec"; accept both spellings.
    if (!kv.count("delays-per-exec") && kv.count("delay-per-exec"))
        kv["delays-per-exec"] = kv["delay-per-exec"];

    static const std::vector<std::string> required = {
        "num-cpu",          "scheduler",       "quantum-cycles",   "batch-process-freq",
        "min-ins",          "max-ins",         "delays-per-exec",  "max-overall-mem",
        "mem-per-frame",    "min-mem-per-proc", "max-mem-per-proc"};
    for (const auto& k : required) {
        if (!kv.count(k) || kv[k].empty()) {
            error = "Missing parameter: " + k;
            return false;
        }
    }

    Config t;
    auto num = [&](const std::string& key, uint64_t lo, uint64_t hi, uint64_t& out) -> bool {
        uint64_t v;
        if (!parseU64(kv[key], v) || v < lo || v > hi) {
            error = "Invalid value for " + key + " (expected integer in [" + std::to_string(lo) +
                    ", " + std::to_string(hi) + "])";
            return false;
        }
        out = v;
        return true;
    };
    auto mem = [&](const std::string& key, uint32_t lo, uint32_t& out) -> bool {
        uint64_t v;
        if (!parseU64(kv[key], v) || v < lo || v > 65536 || !isPow2(v)) {
            error = "Invalid value for " + key + " (must be a power of 2 in [" +
                    std::to_string(lo) + ", 65536])";
            return false;
        }
        out = static_cast<uint32_t>(v);
        return true;
    };

    uint64_t tmp;
    if (!num("num-cpu", 1, 128, tmp)) return false;
    t.numCpu = static_cast<uint32_t>(tmp);

    t.scheduler = lower(kv["scheduler"]);
    if (t.scheduler != "fcfs" && t.scheduler != "rr") {
        error = "Invalid value for scheduler (expected \"fcfs\" or \"rr\")";
        return false;
    }

    if (!num("quantum-cycles", t.scheduler == "rr" ? 1 : 0, TWO32, t.quantumCycles)) return false;
    if (!num("batch-process-freq", 1, TWO32, t.batchProcessFreq)) return false;
    if (!num("min-ins", 1, TWO32, t.minIns)) return false;
    if (!num("max-ins", 1, TWO32, t.maxIns)) return false;
    if (!num("delays-per-exec", 0, TWO32, t.delaysPerExec)) return false;

    if (!mem("max-overall-mem", 64, t.maxOverallMem)) return false;
    if (!mem("mem-per-frame", 32, t.memPerFrame)) return false;
    if (!mem("min-mem-per-proc", 64, t.minMemPerProc)) return false;
    if (!mem("max-mem-per-proc", 64, t.maxMemPerProc)) return false;

    if (t.minIns > t.maxIns) {
        error = "min-ins must be <= max-ins";
        return false;
    }
    if (t.minMemPerProc > t.maxMemPerProc) {
        error = "min-mem-per-proc must be <= max-mem-per-proc";
        return false;
    }
    if (t.memPerFrame > t.maxOverallMem) {
        error = "mem-per-frame must be <= max-overall-mem";
        return false;
    }

    if (kv.count("replacement-policy") && !kv["replacement-policy"].empty()) {
        t.replacementPolicy = lower(kv["replacement-policy"]);
        if (t.replacementPolicy != "fifo" && t.replacementPolicy != "lru") {
            error = "Invalid value for replacement-policy (expected \"fifo\" or \"lru\")";
            return false;
        }
    }

    t.loaded_ = true;
    *this = t;
    return true;
}

std::string Config::summary() const {
    std::ostringstream s;
    s << "num-cpu=" << numCpu << " scheduler=" << scheduler << " quantum-cycles=" << quantumCycles
      << " batch-process-freq=" << batchProcessFreq << " min-ins=" << minIns
      << " max-ins=" << maxIns << " delays-per-exec=" << delaysPerExec
      << " max-overall-mem=" << maxOverallMem << " mem-per-frame=" << memPerFrame
      << " min-mem-per-proc=" << minMemPerProc << " max-mem-per-proc=" << maxMemPerProc
      << " total-frames=" << totalFrames() << " replacement-policy=" << replacementPolicy;
    return s.str();
}
