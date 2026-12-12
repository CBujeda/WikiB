#include "wikib/navigation/SequenceBuilder.hpp"

#include "wikib/core/PathUtils.hpp"

#include <sstream>

namespace wikib::navigation {

SequenceBuilder::SequenceBuilder(const model::SiteTree& tree) {
    // Collect all documents in depth-first pre-order, grouped by their parent directory chain
    std::vector<const model::Node*> orderedDocs;
    tree.forEachNode([&](const model::Node& node) {
        if (node.isDocument()) {
            orderedDocs.push_back(&node);
        }
    });

    for (std::size_t i = 0; i < orderedDocs.size(); ++i) {
        SequenceLinks links;
        if (i > 0) {
            links.previous = orderedDocs[i - 1];
        }
        if (i + 1 < orderedDocs.size()) {
            links.next = orderedDocs[i + 1];
        }
        m_links[orderedDocs[i]] = links;
    }
}

SequenceLinks SequenceBuilder::getLinks(const model::Node& node) const {
    const auto it = m_links.find(&node);
    return (it != m_links.end()) ? it->second : SequenceLinks{};
}

std::string SequenceBuilder::renderFooterHtml(const model::Node& node) const {
    if (!node.isDocument()) {
        return {};
    }

    const SequenceLinks links = getLinks(node);
    if (!links.previous && !links.next) {
        return {};
    }

    std::ostringstream out;
    out << "    <footer>\n"
        << "      <nav aria-label=\"Navegación secuencial\">\n"
        << "        <span>";
    if (links.previous) {
        out << "&larr; Anterior: <a href=\"" << links.previous->url << "\">"
            << core::PathUtils::escapeHtml(links.previous->displayTitle) << "</a>";
    }
    out << "</span>\n"
        << "        <span>";
    if (links.next) {
        out << "Siguiente: <a href=\"" << links.next->url << "\">"
            << core::PathUtils::escapeHtml(links.next->displayTitle) << "</a> &rarr;";
    }
    out << "</span>\n"
        << "      </nav>\n"
        << "    </footer>\n";
    return out.str();
}

} // namespace wikib::navigation
