#include "wikib/parser/HtmlParser.hpp"

#include "wikib/core/PathUtils.hpp"
#include "wikib/parser/FrontmatterParser.hpp"

namespace wikib::parser {

ParsedContent HtmlParser::parse(const std::filesystem::path& sourcePath,
                                const std::filesystem::path& /*relativeOutputPath*/,
                                const core::Config& /*config*/) const {
    const std::string raw = core::PathUtils::readFile(sourcePath);
    auto [meta, body] = FrontmatterParser::extract(raw);

    // Extracción iterativa sin std::regex para evitar desbordamientos de pila en HTML grandes.
    if (meta.title.empty()) {
        if (auto titleOpt = core::PathUtils::extractHtmlTagContent(body, "title")) {
            meta.title = core::PathUtils::trim(*titleOpt);
        }
    }

    if (auto bodyOpt = core::PathUtils::extractHtmlTagContent(body, "body")) {
        body = std::move(*bodyOpt);
    }

    ParsedContent result;
    result.metadata = std::move(meta);
    result.htmlBody = std::move(body);
    return result;
}

} // namespace wikib::parser
