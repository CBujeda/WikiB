#pragma once

#include "wikib/model/Node.hpp"

#include <string>

namespace wikib::render {

class IndexRenderer {
public:
    explicit IndexRenderer(std::string indexTemplate);

    /// Renders the HTML body for a directory's automatic index.html.
    std::string render(const model::Node& dirNode) const;

private:
    std::string m_indexTemplate;
};

} // namespace wikib::render
