#pragma once

#include <optional>
#include <string>
#include <unordered_map>
#include <vector>

namespace wikib::model {

struct Metadata {
    std::string title;
    std::string description;
    std::vector<std::string> tags;
    std::optional<int> order;
    std::unordered_map<std::string, std::string> extra;
};

} // namespace wikib::model
