#include "wikib/render/IndexRenderer.hpp"

#include "wikib/core/PathUtils.hpp"
#include "wikib/render/TemplateEngine.hpp"

#include <sstream>

namespace wikib::render {

IndexRenderer::IndexRenderer(std::string indexTemplate)
    : m_indexTemplate(std::move(indexTemplate)) {}

std::string IndexRenderer::render(const model::Node& dirNode) const {
    std::ostringstream listItems;
    if (dirNode.children.empty()) {
        listItems << "  <li>Sin contenido en esta sección.</li>\n";
    } else {
        for (const auto& child : dirNode.children) {
            const std::string safeTitle = core::PathUtils::escapeHtml(child->displayTitle);
            listItems << "  <li>\n";
            if (dirNode.isRoot()) {
                listItems << "    <a href=\"" << child->url << "\"><span>" << safeTitle << "</span></a>\n";
            } else {
                listItems << "    <a href=\"" << child->url << "\">" << safeTitle << "</a>\n";
            }
            listItems << "  </li>\n";
        }
    }

    const std::string listClassAttr = dirNode.isRoot() ? " class=\"mainPageFormatLink\"" : "";

    // If a custom _index intro explicitly includes a {{children_list}} placeholder, inject it there
    if (!dirNode.htmlBody.empty() && dirNode.htmlBody.find("{{children_list}}") != std::string::npos) {
        std::ostringstream fullList;
        fullList << "<ul" << listClassAttr << ">\n" << listItems.str() << "</ul>\n";
        return TemplateEngine::render(dirNode.htmlBody, {{"children_list", fullList.str()}});
    }

    TemplateEngine::Context ctx;
    ctx["intro"] = dirNode.htmlBody;
    ctx["list_class_attr"] = listClassAttr;
    ctx["items"] = listItems.str();
    ctx["title"] = core::PathUtils::escapeHtml(dirNode.displayTitle);

    return TemplateEngine::render(m_indexTemplate, ctx);
}

} // namespace wikib::render
