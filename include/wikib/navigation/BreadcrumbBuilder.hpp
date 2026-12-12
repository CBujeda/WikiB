#pragma once

#include "wikib/model/Node.hpp"

#include <string>
#include <vector>

namespace wikib::navigation {

struct BreadcrumbItem {
    std::string title;
    std::string url;
    bool isCurrent = false;
};

class BreadcrumbBuilder {
public:
    static std::vector<BreadcrumbItem> build(const model::Node& node);
    static std::string renderHtml(const std::vector<BreadcrumbItem>& items);
};

} // namespace wikib::navigation
