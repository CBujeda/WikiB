#pragma once

#include "wikib/model/Metadata.hpp"
#include "wikib/model/Node.hpp"

#include <string>
#include <vector>

namespace wikib::parser {

struct ParsedContent {
    model::Metadata metadata;
    std::string htmlBody;
    std::vector<model::CompanionFile> companionFiles;
    std::vector<model::ExtraPage> extraPages;
};

} // namespace wikib::parser
