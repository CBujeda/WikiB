#pragma once

#include "wikib/parser/ParsedContent.hpp"

#include <filesystem>
#include <string>

namespace wikib::parser {

class NativeLatexConverter {
public:
    /// Pure-C++ LaTeX-to-HTML converter (fallback when no OS LaTeX engine is installed or when Native mode is selected).
    static ParsedContent convertFile(const std::filesystem::path& rootTexPath);

    /// Converts already-expanded LaTeX source into ParsedContent.
    static ParsedContent convertSource(const std::string& latexSource);
};

} // namespace wikib::parser
