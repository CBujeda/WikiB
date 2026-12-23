#pragma once

#include "wikib/core/Config.hpp"
#include "wikib/parser/ParsedContent.hpp"

#include <filesystem>
#include <optional>
#include <string>

namespace wikib::parser {

class SystemLatexCompiler {
public:
    /// Checks if a given executable exists in PATH.
    static bool isCommandAvailable(const std::string& command);

    /// Detects the best available system LaTeX command based on `preferredCommand` ("auto" or explicit binary name).
    static std::optional<std::string> detectEngine(const std::string& preferredCommand);

    /// Detects whether a .tex document requires a specific TeX engine from magic comments or packages.
    /// Returns "lualatex", "xelatex", "pdflatex", "unicode" (fontspec/polyglossia/etc. without explicit engine),
    /// or std::nullopt if no special engine requirement is detected.
    static std::optional<std::string> detectRequiredTexEngineFromSource(const std::string& texContent);

    /// Compiles a root .tex file using the OS LaTeX engine.
    /// Returns std::nullopt if no engine is available or compilation fails.
    static std::optional<ParsedContent> compile(const std::filesystem::path& rootTexPath,
                                                const std::filesystem::path& relativeOutputPath,
                                                const core::Config& config);
};

} // namespace wikib::parser
