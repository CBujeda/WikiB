#include "wikib/core/Logger.hpp"

#include <iostream>

namespace wikib::core {

bool Logger::s_verbose = false;

void Logger::setVerbose(bool enabled) {
    s_verbose = enabled;
}

void Logger::log(LogLevel level, std::string_view message) {
    if (level == LogLevel::Debug && !s_verbose) {
        return;
    }

    std::ostream& out = (level == LogLevel::Error || level == LogLevel::Warn) ? std::cerr : std::cout;
    switch (level) {
        case LogLevel::Debug: out << "[DEBUG] "; break;
        case LogLevel::Info:  out << "[INFO]  "; break;
        case LogLevel::Warn:  out << "[WARN]  "; break;
        case LogLevel::Error: out << "[ERROR] "; break;
    }
    out << message << '\n';
}

void Logger::debug(std::string_view message) { log(LogLevel::Debug, message); }
void Logger::info(std::string_view message)  { log(LogLevel::Info, message); }
void Logger::warn(std::string_view message)  { log(LogLevel::Warn, message); }
void Logger::error(std::string_view message) { log(LogLevel::Error, message); }

} // namespace wikib::core
