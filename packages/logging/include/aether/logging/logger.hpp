#pragma once

#include <atomic>
#include <chrono>
#include <ctime>
#include <iomanip>
#include <iostream>
#include <mutex>
#include <sstream>
#include <string>
#include <unordered_map>

namespace aether::logging {

enum class Level { Debug, Info, Warn, Error };

inline std::string levelToString(Level lvl) {
    switch (lvl) {
        case Level::Debug: return "debug";
        case Level::Info:  return "info";
        case Level::Warn:  return "warn";
        case Level::Error: return "error";
    }
    return "info";
}

inline std::string escapeJson(const std::string& input) {
    std::string out;
    out.reserve(input.size() + 8);
    for (char c : input) {
        switch (c) {
            case '"':  out += "\\\""; break;
            case '\\': out += "\\\\"; break;
            case '\n': out += "\\n"; break;
            case '\r': out += "\\r"; break;
            case '\t': out += "\\t"; break;
            default:   out += c; break;
        }
    }
    return out;
}

inline std::string isoTimestamp() {
    auto now = std::chrono::system_clock::now();
    std::time_t t = std::chrono::system_clock::to_time_t(now);
    std::tm tmBuf{};
#ifdef _WIN32
    gmtime_s(&tmBuf, &t);
#else
    gmtime_r(&t, &tmBuf);
#endif
    std::ostringstream oss;
    oss << std::put_time(&tmBuf, "%Y-%m-%dT%H:%M:%SZ");
    return oss.str();
}

inline std::string generateRequestId() {
    static std::atomic<uint64_t> counter{1};
    auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(
                  std::chrono::system_clock::now().time_since_epoch())
                  .count();
    std::ostringstream oss;
    oss << "req_" << std::hex << ms << "_" << std::dec << counter.fetch_add(1);
    return oss.str();
}

class Logger {
public:
    explicit Logger(std::string serviceName = "aether-api")
        : service_(std::move(serviceName)) {}

    void log(Level level,
             const std::string& message,
             const std::unordered_map<std::string, std::string>& fields = {}) const {
        std::lock_guard<std::mutex> lock(mutex_);
        std::ostringstream oss;
        oss << "{"
            << "\"timestamp\":\"" << isoTimestamp() << "\","
            << "\"level\":\"" << levelToString(level) << "\","
            << "\"service\":\"" << escapeJson(service_) << "\","
            << "\"message\":\"" << escapeJson(message) << "\"";
        for (const auto& [k, v] : fields) {
            oss << ",\"" << escapeJson(k) << "\":\"" << escapeJson(v) << "\"";
        }
        oss << "}\n";
        std::cout << oss.str() << std::flush;
    }

    void info(const std::string& msg,
              const std::unordered_map<std::string, std::string>& fields = {}) const {
        log(Level::Info, msg, fields);
    }

    void warn(const std::string& msg,
              const std::unordered_map<std::string, std::string>& fields = {}) const {
        log(Level::Warn, msg, fields);
    }

    void error(const std::string& msg,
               const std::unordered_map<std::string, std::string>& fields = {}) const {
        log(Level::Error, msg, fields);
    }

private:
    std::string service_;
    mutable std::mutex mutex_;
};

} // namespace aether::logging
