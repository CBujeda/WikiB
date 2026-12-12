#include "wikib/parser/HtmlParser.hpp"

#include "wikib/core/PathUtils.hpp"
#include "wikib/parser/FrontmatterParser.hpp"

#include <regex>

namespace wikib::parser {

ParsedContent HtmlParser::parse(const std::filesystem::path& sourcePath,
                                const std::filesystem::path& /*relativeOutputPath*/,
                                const core::Config& /*config*/) const {
    const std::string raw = core::PathUtils::readFile(sourcePath);
    auto [meta, body] = FrontmatterParser::extract(raw);

    // If this is a full HTML document, extract <title> (if not in frontmatter) and <body> content
    if (meta.title.empty()) {
        static const std::regex titleRe(R"(<title[^>]*>([\s\S]*?)</title>)", std::regex::icase);
        std::smatch m;
        if (std::regex_search(body, m, titleRe)) {
            meta.title = core::PathUtils::trim(m[1].str());
        }
    }

    static const std::regex bodyRe(R"(<body[^>]*>([\s\S]*?)</body>)", std::regex::icase);
    std::smatch bodyMatch;
    if (std::regex_search(body, bodyMatch, bodyRe)) {
        body = bodyMatch[1].str();
    }

    ParsedContent result;
    result.metadata = std::move(meta);
    result.htmlBody = std::move(body);
    return result;
}

} // namespace wikib::parser
