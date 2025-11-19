#ifndef LOGGER_H
#define LOGGER_H

#include <string>
#include <fstream>
#include <mutex>
#include <chrono>
#include <sstream>
#include <iomanip>
#include <iostream>
#include <ctime>

enum class LogLevel {
    DEBUG,
    INFO,
    WARNING,
    ERROR
};

class Logger {
public:
    static Logger& getInstance() {
        static Logger instance;
        return instance;
    }

    Logger(const Logger&) = delete;
    Logger& operator=(const Logger&) = delete;
    Logger(Logger&&) = delete;
    Logger& operator=(Logger&&) = delete;

    void log(LogLevel level, const std::string& message) {
        std::lock_guard<std::mutex> lock(mutex_);

        auto now = std::chrono::system_clock::now();
        auto time_t = std::chrono::system_clock::to_time_t(now);

        std::tm tm{};
#if defined(_WIN32)
        localtime_s(&tm, &time_t);
#else
        localtime_r(&time_t, &tm);
#endif

        std::stringstream ss;
        ss << "[" << std::put_time(&tm, "%Y-%m-%d %H:%M:%S") << "] ";
        ss << "[" << getLevelString(level) << "] ";
        ss << message;

        std::string full = ss.str();

        if (log_to_console_) {
            std::cout << full << std::endl;
        }

        if (log_to_file_ && file_.is_open()) {
            file_ << full << std::endl;
            file_.flush();
        }
    }

    void debug(const std::string& msg) { log(LogLevel::DEBUG, msg); }
    void info(const std::string& msg) { log(LogLevel::INFO, msg); }
    void warning(const std::string& msg) { log(LogLevel::WARNING, msg); }
    void error(const std::string& msg) { log(LogLevel::ERROR, msg); }

    void setLogToFile(bool enabled, const std::string& filename = "orchestrator.log") {
        std::lock_guard<std::mutex> lock(mutex_);
        log_to_file_ = enabled;

        if (enabled && !file_.is_open()) {
            file_.open(filename, std::ios::app);
        }
        else if (!enabled && file_.is_open()) {
            file_.close();
        }
    }

    void setLogToConsole(bool enabled) {
        std::lock_guard<std::mutex> lock(mutex_);
        log_to_console_ = enabled;
    }

private:
    Logger()
        : log_to_console_(true)
        , log_to_file_(false)
    {
    }

    ~Logger() {
        if (file_.is_open()) {
            file_.close();
        }
    }

    std::string getLevelString(LogLevel level) const {
        switch (level) {
        case LogLevel::DEBUG:   return "DEBUG";
        case LogLevel::INFO:    return "INFO";
        case LogLevel::WARNING: return "WARNING";
        case LogLevel::ERROR:   return "ERROR";
        default:                return "UNKNOWN";
        }
    }

    std::mutex mutex_;
    std::ofstream file_;
    bool log_to_console_;
    bool log_to_file_;
};

#define LOG_DEBUG(msg)   Logger::getInstance().debug(msg)
#define LOG_INFO(msg)    Logger::getInstance().info(msg)
#define LOG_WARNING(msg) Logger::getInstance().warning(msg)
#define LOG_ERROR(msg)   Logger::getInstance().error(msg)

#endif // LOGGER_H
