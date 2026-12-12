#pragma once

#include "wikib/parser/IParser.hpp"

#include <string>

namespace wikib::parser {

class MarkdownParser final : public IParser {
public:
    ParsedContent parse(const std::filesystem::path& sourcePath,
                        const std::filesystem::path& relativeOutputPath,
                        const core::Config& config) const override;

    /// Converts raw Markdown text (without frontmatter) into HTML.
    static std::string convertToHtml(const std::string& markdown);
};

} // namespace wikib::parser
