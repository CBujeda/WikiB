#pragma once

#include "wikib/model/Node.hpp"
#include "wikib/model/SiteTree.hpp"

#include <string>
#include <unordered_map>
#include <vector>

namespace wikib::navigation {

struct SequenceLinks {
    const model::Node* previous = nullptr;
    const model::Node* next = nullptr;
};

class SequenceBuilder {
public:
    /// Precomputes Previous / Next links for every document node in reading order.
    explicit SequenceBuilder(const model::SiteTree& tree);

    SequenceLinks getLinks(const model::Node& node) const;
    std::string renderFooterHtml(const model::Node& node) const;

private:
    std::unordered_map<const model::Node*, SequenceLinks> m_links;
};

} // namespace wikib::navigation
