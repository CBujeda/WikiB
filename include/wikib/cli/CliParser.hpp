#pragma once

#include "wikib/core/Config.hpp"

#include <string>

namespace wikib::cli {

struct CliResult {
    core::Config config;
    bool shouldExit = false;
    int exitCode = 0;
};

class CliParser {
public:
    static CliResult parse(int argc, char* argv[]);
    static void printUsage(const std::string& programName);
};

} // namespace wikib::cli
