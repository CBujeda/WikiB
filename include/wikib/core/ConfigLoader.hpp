#pragma once

#include "wikib/core/Config.hpp"

#include <filesystem>

namespace wikib::core {

class ConfigLoader {
public:
    /// Loads key=value configuration from a .conf file into `config`.
    /// If the file does not exist and `required` is false, creates a default config file automatically.
    static bool loadFromFile(const std::filesystem::path& filePath, Config& config, bool required = false);

    /// Writes a default wikib.conf file at `filePath`.
    static bool writeDefaultConfig(const std::filesystem::path& filePath);

    /// Parses a string into LatexMode ("auto", "system", "native").
    static LatexMode parseLatexMode(const std::string& value);
};

} // namespace wikib::core
