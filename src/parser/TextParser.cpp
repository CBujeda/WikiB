#include "wikib/parser/TextParser.hpp"

#include "wikib/core/PathUtils.hpp"
#include "wikib/parser/FrontmatterParser.hpp"

namespace wikib::parser {

ParsedContent TextParser::parse(const std::filesystem::path& sourcePath,
                                const std::filesystem::path& /*relativeOutputPath*/,
                                const core::Config& /*config*/) const {
    const std::string raw = core::PathUtils::readFile(sourcePath);
    auto [meta, body] = FrontmatterParser::extract(raw);

    ParsedContent result;
    result.metadata = std::move(meta);
    result.htmlBody = "<pre class=\"plain-text\">" + core::PathUtils::escapeHtml(body) + "</pre>\n";
    return result;
}

} // namespace wikib::parser
