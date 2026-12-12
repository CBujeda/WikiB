#pragma once

#include "wikib/core/Config.hpp"
#include "wikib/parser/ParsedContent.hpp"

#include <filesystem>

namespace wikib::parser {

class IParser {
public:
    virtual ~IParser() = default;

    /// Parses a source document into metadata + HTML body (+ optional companion files like compiled PDFs).
    virtual ParsedContent parse(const std::filesystem::path& sourcePath,
                                const std::filesystem::path& relativeOutputPath,
                                const core::Config& config) const = 0;
};

} // namespace wikib::parser
