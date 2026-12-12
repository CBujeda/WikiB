#include "wikib/render/PageRenderer.hpp"

#include "wikib/core/PathUtils.hpp"
#include "wikib/navigation/BreadcrumbBuilder.hpp"
#include "wikib/navigation/SidebarBuilder.hpp"
#include "wikib/render/TemplateEngine.hpp"

namespace wikib::render {

PageRenderer::PageRenderer(const core::Config& config,
                           std::string baseTemplate,
                           std::string indexTemplate)
    : m_config(config),
      m_baseTemplate(std::move(baseTemplate)),
      m_indexRenderer(std::move(indexTemplate)) {}

std::string PageRenderer::renderPage(const model::Node& node,
                                     const navigation::SequenceBuilder& sequence) const {
    const auto breadcrumbs = navigation::BreadcrumbBuilder::build(node);
    const auto sidebar = navigation::SidebarBuilder::build(node);

    const std::string pageTitle = node.displayTitle.empty() ? m_config.siteTitle : node.displayTitle;
    const std::string bodyHtml = node.isDirectory() ? m_indexRenderer.render(node) : node.htmlBody;

    TemplateEngine::Context ctx;
    ctx["lang"] = core::PathUtils::escapeHtml(m_config.language);
    ctx["title"] = core::PathUtils::escapeHtml(pageTitle);
    ctx["site_title"] = core::PathUtils::escapeHtml(m_config.siteTitle);
    ctx["breadcrumbs"] = navigation::BreadcrumbBuilder::renderHtml(breadcrumbs);
    ctx["sidebar_class_attr"] = sidebar.isIndexPage ? " class=\"sidebar-indice\"" : "";
    ctx["directory_url"] = sidebar.directoryUrl;
    ctx["sidebar_items"] = navigation::SidebarBuilder::renderListHtml(sidebar);
    ctx["content"] = bodyHtml;
    ctx["sequence_footer"] = sequence.renderFooterHtml(node);

    return TemplateEngine::render(m_baseTemplate, ctx);
}

std::string PageRenderer::renderExtraPage(const model::Node& ownerNode,
                                          const model::ExtraPage& extraPage) const {
    auto breadcrumbs = navigation::BreadcrumbBuilder::build(ownerNode);
    if (!breadcrumbs.empty()) {
        breadcrumbs.back().isCurrent = false;
    }
    breadcrumbs.push_back(navigation::BreadcrumbItem{
        "PDF",
        core::PathUtils::toWebUrl(extraPage.outputRelativePath, false),
        true
    });

    const auto sidebar = navigation::SidebarBuilder::build(ownerNode);
    const std::string pageTitle = extraPage.title.empty() ? (ownerNode.displayTitle + " (PDF)") : extraPage.title;

    TemplateEngine::Context ctx;
    ctx["lang"] = core::PathUtils::escapeHtml(m_config.language);
    ctx["title"] = core::PathUtils::escapeHtml(pageTitle);
    ctx["site_title"] = core::PathUtils::escapeHtml(m_config.siteTitle);
    ctx["breadcrumbs"] = navigation::BreadcrumbBuilder::renderHtml(breadcrumbs);
    ctx["sidebar_class_attr"] = "";
    ctx["directory_url"] = sidebar.directoryUrl;
    ctx["sidebar_items"] = navigation::SidebarBuilder::renderListHtml(sidebar);
    ctx["content"] = extraPage.htmlBody;
    ctx["sequence_footer"] = "";

    return TemplateEngine::render(m_baseTemplate, ctx);
}

} // namespace wikib::render
