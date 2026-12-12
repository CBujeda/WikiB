#pragma once

#include "wikib/core/Config.hpp"
#include "wikib/model/Node.hpp"
#include "wikib/navigation/SequenceBuilder.hpp"
#include "wikib/render/IndexRenderer.hpp"

#include <string>

namespace wikib::render {

class PageRenderer {
public:
    PageRenderer(const core::Config& config,
                 std::string baseTemplate,
                 std::string indexTemplate);

    /// Renders a complete HTML document for either a directory index or a content page.
    std::string renderPage(const model::Node& node,
                           const navigation::SequenceBuilder& sequence) const;

    /// Renders an auxiliary page associated with a document (e.g. the PDF viewer page for a .tex document).
    std::string renderExtraPage(const model::Node& ownerNode,
                                const model::ExtraPage& extraPage) const;

private:
    const core::Config& m_config;
    std::string m_baseTemplate;
    IndexRenderer m_indexRenderer;
};

} // namespace wikib::render
