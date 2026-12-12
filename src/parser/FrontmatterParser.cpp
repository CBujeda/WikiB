#include "wikib/parser/FrontmatterParser.hpp"

#include "wikib/core/PathUtils.hpp"

#include <sstream>

namespace wikib::parser {

namespace {

std::string unquote(std::string_view value) {
    std::string trimmed = core::PathUtils::trim(value);
    if (trimmed.size() >= 2 &&
        ((trimmed.front() == '"' && trimmed.back() == '"') ||
         (trimmed.front() == '\'' && trimmed.back() == '\''))) {
        return trimmed.substr(1, trimmed.size() - 2);
    }
    return trimmed;
}

std::vector<std::string> parseInlineList(std::string_view raw) {
    std::vector<std::string> items;
    std::string trimmed = core::PathUtils::trim(raw);
    if (trimmed.size() >= 2 && trimmed.front() == '[' && trimmed.back() == ']') {
        trimmed = trimmed.substr(1, trimmed.size() - 2);
    }
    std::istringstream ss(trimmed);
    std::string token;
    while (std::getline(ss, token, ',')) {
        std::string item = unquote(token);
        if (!item.empty()) {
            items.push_back(std::move(item));
        }
    }
    return items;
}

} // namespace

std::pair<model::Metadata, std::string> FrontmatterParser::extract(const std::string& rawContent) {
    model::Metadata meta;

    // Handle UTF-8 BOM if present
    std::size_t startPos = 0;
    if (rawContent.size() >= 3 &&
        static_cast<unsigned char>(rawContent[0]) == 0xEF &&
        static_cast<unsigned char>(rawContent[1]) == 0xBB &&
        static_cast<unsigned char>(rawContent[2]) == 0xBF) {
        startPos = 3;
    }

    if (rawContent.compare(startPos, 3, "---") != 0) {
        return {meta, rawContent.substr(startPos)};
    }

    std::size_t firstLineEnd = rawContent.find('\n', startPos);
    if (firstLineEnd == std::string::npos) {
        return {meta, rawContent.substr(startPos)};
    }

    const std::string firstLine = core::PathUtils::trim(rawContent.substr(startPos, firstLineEnd - startPos));
    if (firstLine != "---") {
        return {meta, rawContent.substr(startPos)};
    }

    std::size_t pos = firstLineEnd + 1;
    std::size_t closingEnd = std::string::npos;
    std::string yamlBlock;

    while (pos < rawContent.size()) {
        std::size_t nextNl = rawContent.find('\n', pos);
        std::size_t lineLen = (nextNl == std::string::npos) ? (rawContent.size() - pos) : (nextNl - pos);
        std::string line = rawContent.substr(pos, lineLen);
        if (core::PathUtils::trim(line) == "---") {
            closingEnd = (nextNl == std::string::npos) ? rawContent.size() : (nextNl + 1);
            break;
        }
        yamlBlock += line;
        yamlBlock.push_back('\n');
        if (nextNl == std::string::npos) {
            break;
        }
        pos = nextNl + 1;
    }

    if (closingEnd == std::string::npos) {
        return {meta, rawContent.substr(startPos)};
    }

    std::istringstream in(yamlBlock);
    std::string line;
    bool readingTagsList = false;

    while (std::getline(in, line)) {
        const std::string trimmed = core::PathUtils::trim(line);
        if (trimmed.empty() || trimmed[0] == '#') {
            continue;
        }

        if (readingTagsList && trimmed.starts_with("- ")) {
            std::string item = unquote(trimmed.substr(2));
            if (!item.empty()) {
                meta.tags.push_back(std::move(item));
            }
            continue;
        }
        readingTagsList = false;

        const auto colon = trimmed.find(':');
        if (colon == std::string::npos) {
            continue;
        }

        const std::string key = core::PathUtils::toLower(core::PathUtils::trim(trimmed.substr(0, colon)));
        const std::string rawVal = core::PathUtils::trim(trimmed.substr(colon + 1));

        if (key == "title") {
            meta.title = unquote(rawVal);
        } else if (key == "description") {
            meta.description = unquote(rawVal);
        } else if (key == "order") {
            try {
                meta.order = std::stoi(unquote(rawVal));
            } catch (...) {
            }
        } else if (key == "tags") {
            if (rawVal.empty()) {
                readingTagsList = true;
            } else {
                meta.tags = parseInlineList(rawVal);
            }
        } else {
            meta.extra[key] = unquote(rawVal);
        }
    }

    return {meta, rawContent.substr(closingEnd)};
}

} // namespace wikib::parser
