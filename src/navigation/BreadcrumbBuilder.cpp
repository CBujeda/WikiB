#include "wikib/navigation/BreadcrumbBuilder.hpp"

#include "wikib/core/PathUtils.hpp"

#include <algorithm>
#include <sstream>

namespace wikib::navigation {

std::vector<BreadcrumbItem> BreadcrumbBuilder::build(const model::Node& node) {
    std::vector<BreadcrumbItem> trail;
    const model::Node* cur = &node;
    while (cur != nullptr) {
        trail.push_back(BreadcrumbItem{
            cur->displayTitle,
            cur->url,
            cur == &node
        });
        cur = cur->parent;
    }
    std::reverse(trail.begin(), trail.end());
    return trail;
}

std::string BreadcrumbBuilder::renderHtml(const std::vector<BreadcrumbItem>& items) {
    std::ostringstream out;
    for (std::size_t i = 0; i < items.size(); ++i) {
        const auto& item = items[i];
        const std::string safeTitle = core::PathUtils::escapeHtml(item.title);
        if (i + 1 < items.size()) {
            out << "<a href=\"" << item.url << "\">" << safeTitle << "</a> / ";
        } else {
            out << "<strong>" << safeTitle << "</strong>";
        }
    }
    return out.str();
}

} // namespace wikib::navigation
