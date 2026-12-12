#pragma once

#include "wikib/model/Node.hpp"

#include <string>
#include <vector>

namespace wikib::navigation {

struct SidebarItem {
    std::string title;
    std::string url;
    bool isCurrent = false;
    bool isDirectory = false;
};

struct SidebarModel {
    std::string directoryUrl;
    bool isIndexPage = false;
    std::vector<SidebarItem> items;
};

class SidebarBuilder {
public:
    static SidebarModel build(const model::Node& node);
    static std::string renderListHtml(const SidebarModel& sidebar);
};

} // namespace wikib::navigation
