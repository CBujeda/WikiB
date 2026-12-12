#pragma once

#include "wikib/parser/IParser.hpp"

namespace wikib::parser {

class LatexParser final : public IParser {
public:
    ParsedContent parse(const std::filesystem::path& sourcePath,
                        const std::filesystem::path& relativeOutputPath,
                        const core::Config& config) const override;
};

} // namespace wikib::parser
