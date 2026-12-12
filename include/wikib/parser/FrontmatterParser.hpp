#pragma once

#include "wikib/model/Metadata.hpp"

#include <string>
#include <utility>

namespace wikib::parser {

class FrontmatterParser {
public:
    /// Extracts optional YAML frontmatter (`--- ... ---`) at the top of a file.
    /// Returns {Metadata, remainingBody}.
    static std::pair<model::Metadata, std::string> extract(const std::string& rawContent);
};

} // namespace wikib::parser
