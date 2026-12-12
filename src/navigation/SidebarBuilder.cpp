#include "wikib/navigation/SidebarBuilder.hpp"

#include "wikib/core/PathUtils.hpp"

#include <sstream>

namespace wikib::navigation {

SidebarModel SidebarBuilder::build(const model::Node& node) {
    SidebarModel model;
    const model::Node* container = node.isDirectory() ? &node : node.parent;
    model.isIndexPage = node.isDirectory();
    model.directoryUrl = container ? container->url : "/";

    if (container) {
        for (const auto& child : container->children) {
            model.items.push_back(SidebarItem{
                child->displayTitle,
                child->url,
                child.get() == &node,
                child->isDirectory()
            });
        }
    }
    return model;
}

std::string SidebarBuilder::renderListHtml(const SidebarModel& sidebar) {
    if (sidebar.items.empty()) {
        return "<li>Sin archivos</li>\n";
    }

    std::ostringstream out;
    for (const auto& item : sidebar.items) {
        out << "        <li>\n"
            << "          <a href=\"" << item.url << "\"";
        if (item.isCurrent) {
            out << " aria-current=\"page\"";
        }
        out << ">" << core::PathUtils::escapeHtml(item.title) << "</a>\n"
            << "        </li>\n";
    }
    return out.str();
}

} // namespace wikib::navigation
