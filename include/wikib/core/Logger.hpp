#pragma once

#include <string_view>

namespace wikib::core {

enum class LogLevel {
    Debug,
    Info,
    Warn,
    Error
};

class Logger {
public:
    static void setVerbose(bool enabled);
    static void log(LogLevel level, std::string_view message);
    static void debug(std::string_view message);
    static void info(std::string_view message);
    static void warn(std::string_view message);
    static void error(std::string_view message);

private:
    static bool s_verbose;
};

} // namespace wikib::core
