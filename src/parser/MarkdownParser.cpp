#include "wikib/parser/MarkdownParser.hpp"

#include "wikib/core/PathUtils.hpp"
#include "wikib/parser/FrontmatterParser.hpp"

#include <algorithm>
#include <cctype>
#include <sstream>
#include <string>
#include <vector>

namespace wikib::parser {

namespace {

std::vector<std::string> splitLines(const std::string& text) {
    std::vector<std::string> lines;
    std::istringstream in(text);
    std::string line;
    while (std::getline(in, line)) {
        if (!line.empty() && line.back() == '\r') {
            line.pop_back();
        }
        lines.push_back(std::move(line));
    }
    return lines;
}

bool isHorizontalRule(const std::string& trimmed) {
    if (trimmed.size() < 3) {
        return false;
    }
    char marker = 0;
    std::size_t count = 0;
    for (char c : trimmed) {
        if (c == ' ' || c == '\t') {
            continue;
        }
        if (c != '-' && c != '*' && c != '_') {
            return false;
        }
        if (marker == 0) {
            marker = c;
        } else if (c != marker) {
            return false;
        }
        ++count;
    }
    return count >= 3;
}

bool isUnorderedListItem(const std::string& line, std::string& outText) {
    std::size_t i = 0;
    while (i < line.size() && (line[i] == ' ' || line[i] == '\t')) ++i;
    if (i + 1 < line.size() && (line[i] == '-' || line[i] == '*' || line[i] == '+') && line[i + 1] == ' ') {
        outText = line.substr(i + 2);
        return true;
    }
    return false;
}

bool isOrderedListItem(const std::string& line, std::string& outText) {
    std::size_t i = 0;
    while (i < line.size() && (line[i] == ' ' || line[i] == '\t')) ++i;
    std::size_t digits = 0;
    while (i < line.size() && std::isdigit(static_cast<unsigned char>(line[i]))) {
        ++i;
        ++digits;
    }
    if (digits > 0 && i + 1 < line.size() && (line[i] == '.' || line[i] == ')') && line[i + 1] == ' ') {
        outText = line.substr(i + 2);
        return true;
    }
    return false;
}

bool isTableSeparatorLine(const std::string& trimmed) {
    if (trimmed.find('|') == std::string::npos || trimmed.find('-') == std::string::npos) {
        return false;
    }
    for (char c : trimmed) {
        if (c != '|' && c != '-' && c != ':' && c != ' ' && c != '\t') {
            return false;
        }
    }
    return true;
}

std::vector<std::string> splitTableCells(const std::string& line) {
    std::string trimmed = core::PathUtils::trim(line);
    if (!trimmed.empty() && trimmed.front() == '|') trimmed.erase(0, 1);
    if (!trimmed.empty() && trimmed.back() == '|') trimmed.pop_back();

    std::vector<std::string> cells;
    std::string cell;
    for (std::size_t i = 0; i < trimmed.size(); ++i) {
        if (trimmed[i] == '\\' && i + 1 < trimmed.size() && trimmed[i + 1] == '|') {
            cell.push_back('|');
            ++i;
        } else if (trimmed[i] == '|') {
            cells.push_back(core::PathUtils::trim(cell));
            cell.clear();
        } else {
            cell.push_back(trimmed[i]);
        }
    }
    cells.push_back(core::PathUtils::trim(cell));
    return cells;
}

std::string extractLeadingHtmlBlockTag(const std::string& trimmed) {
    if (trimmed.size() < 3 || trimmed[0] != '<') {
        return {};
    }
    if (trimmed.starts_with("<!--")) {
        return "!--";
    }
    std::size_t i = 1;
    if (i < trimmed.size() && trimmed[i] == '/') {
        return {};
    }
    std::string tag;
    while (i < trimmed.size() && (std::isalnum(static_cast<unsigned char>(trimmed[i])))) {
        tag.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(trimmed[i]))));
        ++i;
    }
    if (tag.empty()) {
        return {};
    }
    if (i < trimmed.size() && trimmed[i] != ' ' && trimmed[i] != '>' && trimmed[i] != '/' && trimmed[i] != '\t') {
        return {};
    }

    static const std::vector<std::string> blockTags = {
        "div", "p", "table", "thead", "tbody", "tr", "ul", "ol", "li",
        "h1", "h2", "h3", "h4", "h5", "h6", "pre", "blockquote",
        "section", "article", "aside", "header", "footer", "nav",
        "details", "summary", "figure", "figcaption", "form", "fieldset",
        "hr", "iframe", "object", "script", "style", "canvas", "svg"
    };
    if (std::find(blockTags.begin(), blockTags.end(), tag) != blockTags.end()) {
        return tag;
    }
    return {};
}

int countTagOccurrences(const std::string& line, const std::string& tag, bool closing) {
    const std::string lower = core::PathUtils::toLower(line);
    const std::string needle = closing ? ("</" + tag) : ("<" + tag);
    int count = 0;
    std::size_t pos = 0;
    while ((pos = lower.find(needle, pos)) != std::string::npos) {
        const std::size_t after = pos + needle.size();
        if (after >= lower.size() || lower[after] == '>' || lower[after] == ' ' ||
            lower[after] == '\t' || lower[after] == '/') {
            ++count;
        }
        pos = after;
    }
    return count;
}

std::string renderInline(const std::string& text) {
    std::string out;
    out.reserve(text.size() + 32);

    std::size_t i = 0;
    const std::size_t n = text.size();

    while (i < n) {
        // 1. Backslash escapes for Markdown punctuation
        if (text[i] == '\\' && i + 1 < n) {
            const char next = text[i + 1];
            if (next == '*' || next == '_' || next == '`' || next == '[' || next == ']' ||
                next == '(' || next == ')' || next == '#' || next == '\\' || next == '~') {
                out.push_back(next);
                i += 2;
                continue;
            }
        }

        // 2. Display math $$...$$ (preserve verbatim for KaTeX)
        if (text[i] == '$' && i + 1 < n && text[i + 1] == '$') {
            const std::size_t close = text.find("$$", i + 2);
            if (close != std::string::npos) {
                out.append(text.substr(i, close - i + 2));
                i = close + 2;
                continue;
            }
        }

        // 3. Inline math $...$ (preserve verbatim for KaTeX)
        if (text[i] == '$' && (i == 0 || text[i - 1] != '\\')) {
            std::size_t close = i + 1;
            while (close < n) {
                if (text[close] == '$' && text[close - 1] != '\\') {
                    break;
                }
                ++close;
            }
            if (close < n && close > i + 1) {
                out.append(text.substr(i, close - i + 1));
                i = close + 1;
                continue;
            }
        }

        // 4. Inline code `...`
        if (text[i] == '`') {
            const std::size_t close = text.find('`', i + 1);
            if (close != std::string::npos) {
                out += "<code>";
                out += core::PathUtils::escapeHtml(text.substr(i + 1, close - i - 1));
                out += "</code>";
                i = close + 1;
                continue;
            }
        }

        // 5. Preserve inline HTML tags (e.g. <strong>, <em>, <a href="...">, <br>)
        if (text[i] == '<') {
            const std::size_t close = text.find('>', i + 1);
            if (close != std::string::npos && close > i + 1) {
                const char second = text[i + 1];
                if (std::isalpha(static_cast<unsigned char>(second)) || second == '/' || second == '!') {
                    out.append(text.substr(i, close - i + 1));
                    i = close + 1;
                    continue;
                }
            }
        }

        // 6. Image ![alt](url)
        if (text[i] == '!' && i + 1 < n && text[i + 1] == '[') {
            const std::size_t altEnd = text.find(']', i + 2);
            if (altEnd != std::string::npos && altEnd + 1 < n && text[altEnd + 1] == '(') {
                const std::size_t urlEnd = text.find(')', altEnd + 2);
                if (urlEnd != std::string::npos) {
                    const std::string alt = core::PathUtils::escapeHtml(text.substr(i + 2, altEnd - (i + 2)));
                    const std::string url = core::PathUtils::escapeHtml(text.substr(altEnd + 2, urlEnd - (altEnd + 2)));
                    out += "<img src=\"" + url + "\" alt=\"" + alt + "\">";
                    i = urlEnd + 1;
                    continue;
                }
            }
        }

        // 7. Link [label](url)
        if (text[i] == '[') {
            const std::size_t labelEnd = text.find(']', i + 1);
            if (labelEnd != std::string::npos && labelEnd + 1 < n && text[labelEnd + 1] == '(') {
                const std::size_t urlEnd = text.find(')', labelEnd + 2);
                if (urlEnd != std::string::npos) {
                    const std::string label = renderInline(text.substr(i + 1, labelEnd - (i + 1)));
                    const std::string url = core::PathUtils::escapeHtml(text.substr(labelEnd + 2, urlEnd - (labelEnd + 2)));
                    out += "<a href=\"" + url + "\">" + label + "</a>";
                    i = urlEnd + 1;
                    continue;
                }
            }
        }

        // 8. Strikethrough ~~...~~
        if (text[i] == '~' && i + 1 < n && text[i + 1] == '~') {
            const std::size_t close = text.find("~~", i + 2);
            if (close != std::string::npos) {
                out += "<del>" + renderInline(text.substr(i + 2, close - (i + 2))) + "</del>";
                i = close + 2;
                continue;
            }
        }

        // 9. Bold + Italic ***...***
        if (text[i] == '*' && i + 2 < n && text[i + 1] == '*' && text[i + 2] == '*') {
            const std::size_t close = text.find("***", i + 3);
            if (close != std::string::npos) {
                out += "<strong><em>" + renderInline(text.substr(i + 3, close - (i + 3))) + "</em></strong>";
                i = close + 3;
                continue;
            }
        }

        // 10. Bold **...** or __...__
        if ((text[i] == '*' && i + 1 < n && text[i + 1] == '*') ||
            (text[i] == '_' && i + 1 < n && text[i + 1] == '_')) {
            const std::string delim = text.substr(i, 2);
            const std::size_t close = text.find(delim, i + 2);
            if (close != std::string::npos) {
                out += "<strong>" + renderInline(text.substr(i + 2, close - (i + 2))) + "</strong>";
                i = close + 2;
                continue;
            }
        }

        // 11. Italic *...*
        if (text[i] == '*') {
            const std::size_t close = text.find('*', i + 1);
            if (close != std::string::npos && close > i + 1) {
                out += "<em>" + renderInline(text.substr(i + 1, close - (i + 1))) + "</em>";
                i = close + 1;
                continue;
            }
        }

        // 12. Italic _..._ (only at word boundaries to avoid breaking snake_case identifiers)
        if (text[i] == '_' && (i == 0 || !std::isalnum(static_cast<unsigned char>(text[i - 1])))) {
            const std::size_t close = text.find('_', i + 1);
            if (close != std::string::npos && close > i + 1 &&
                (close + 1 >= n || !std::isalnum(static_cast<unsigned char>(text[close + 1])))) {
                out += "<em>" + renderInline(text.substr(i + 1, close - (i + 1))) + "</em>";
                i = close + 1;
                continue;
            }
        }

        out.push_back(text[i]);
        ++i;
    }

    return out;
}

} // namespace

std::string MarkdownParser::convertToHtml(const std::string& markdown) {
    const auto lines = splitLines(markdown);
    std::ostringstream out;
    std::size_t i = 0;
    const std::size_t n = lines.size();

    while (i < n) {
        const std::string& line = lines[i];
        const std::string trimmed = core::PathUtils::trim(line);

        if (trimmed.empty()) {
            ++i;
            continue;
        }

        // 1. Fenced code block (``` or ~~~)
        if (trimmed.starts_with("```") || trimmed.starts_with("~~~")) {
            const std::string fence = trimmed.substr(0, 3);
            const std::string lang = core::PathUtils::trim(trimmed.substr(3));
            ++i;
            std::ostringstream code;
            while (i < n && !core::PathUtils::trim(lines[i]).starts_with(fence)) {
                code << lines[i] << '\n';
                ++i;
            }
            if (i < n) {
                ++i;
            }
            if (!lang.empty()) {
                out << "<pre><code class=\"language-" << core::PathUtils::escapeHtml(lang) << "\">";
            } else {
                out << "<pre><code>";
            }
            out << core::PathUtils::escapeHtml(code.str()) << "</code></pre>\n";
            continue;
        }

        // 2. Display math block $$ ... $$
        if (trimmed.starts_with("$$")) {
            out << line << '\n';
            if (trimmed.size() > 2 && trimmed.ends_with("$$")) {
                ++i;
                continue;
            }
            ++i;
            while (i < n) {
                out << lines[i] << '\n';
                if (core::PathUtils::trim(lines[i]).ends_with("$$")) {
                    ++i;
                    break;
                }
                ++i;
            }
            continue;
        }

        // 3. Raw HTML block (preserves custom widgets, diagrams, quizzes, tables, etc.)
        if (const std::string blockTag = extractLeadingHtmlBlockTag(trimmed); !blockTag.empty()) {
            if (blockTag == "!--") {
                while (i < n) {
                    out << lines[i] << '\n';
                    if (lines[i].find("-->") != std::string::npos) {
                        ++i;
                        break;
                    }
                    ++i;
                }
                continue;
            }

            if (blockTag == "hr") {
                out << line << '\n';
                ++i;
                continue;
            }

            int depth = 0;
            while (i < n) {
                out << lines[i] << '\n';
                depth += countTagOccurrences(lines[i], blockTag, false);
                depth -= countTagOccurrences(lines[i], blockTag, true);
                ++i;
                if (depth <= 0) {
                    break;
                }
            }
            continue;
        }

        // 4. ATX Headings (# .. ######)
        if (trimmed[0] == '#') {
            std::size_t level = 0;
            while (level < trimmed.size() && level < 6 && trimmed[level] == '#') {
                ++level;
            }
            if (level < trimmed.size() && trimmed[level] == ' ') {
                std::string headingText = core::PathUtils::trim(trimmed.substr(level + 1));
                while (!headingText.empty() && headingText.back() == '#') {
                    headingText.pop_back();
                }
                headingText = core::PathUtils::trim(headingText);
                out << "<h" << level << ">" << renderInline(headingText) << "</h" << level << ">\n";
                ++i;
                continue;
            }
        }

        // 5. Horizontal rule
        if (isHorizontalRule(trimmed)) {
            out << "<hr>\n";
            ++i;
            continue;
        }

        // 6. Blockquote
        if (trimmed[0] == '>') {
            std::ostringstream quoteBody;
            while (i < n) {
                const std::string qt = core::PathUtils::trim(lines[i]);
                if (qt.empty() || qt[0] != '>') {
                    break;
                }
                std::string stripped = qt.substr(1);
                if (!stripped.empty() && stripped[0] == ' ') {
                    stripped.erase(0, 1);
                }
                quoteBody << stripped << '\n';
                ++i;
            }
            out << "<blockquote>\n" << convertToHtml(quoteBody.str()) << "</blockquote>\n";
            continue;
        }

        // 7. GFM Table
        if (trimmed.find('|') != std::string::npos && i + 1 < n &&
            isTableSeparatorLine(core::PathUtils::trim(lines[i + 1]))) {
            const auto headers = splitTableCells(lines[i]);
            i += 2;
            out << "<table>\n<thead>\n<tr>";
            for (const auto& h : headers) {
                out << "<th>" << renderInline(h) << "</th>";
            }
            out << "</tr>\n</thead>\n<tbody>\n";
            while (i < n) {
                const std::string rowTrimmed = core::PathUtils::trim(lines[i]);
                if (rowTrimmed.empty() || rowTrimmed.find('|') == std::string::npos) {
                    break;
                }
                const auto cells = splitTableCells(lines[i]);
                out << "<tr>";
                for (const auto& cell : cells) {
                    out << "<td>" << renderInline(cell) << "</td>";
                }
                out << "</tr>\n";
                ++i;
            }
            out << "</tbody>\n</table>\n";
            continue;
        }

        // 8. Unordered list
        std::string itemText;
        if (isUnorderedListItem(line, itemText)) {
            out << "<ul>\n";
            while (i < n && isUnorderedListItem(lines[i], itemText)) {
                out << "  <li>" << renderInline(itemText) << "</li>\n";
                ++i;
            }
            out << "</ul>\n";
            continue;
        }

        // 9. Ordered list
        if (isOrderedListItem(line, itemText)) {
            out << "<ol>\n";
            while (i < n && isOrderedListItem(lines[i], itemText)) {
                out << "  <li>" << renderInline(itemText) << "</li>\n";
                ++i;
            }
            out << "</ol>\n";
            continue;
        }

        // 10. Paragraph (collect contiguous plain lines)
        std::string para;
        while (i < n) {
            const std::string curTrimmed = core::PathUtils::trim(lines[i]);
            if (curTrimmed.empty() ||
                curTrimmed.starts_with("```") ||
                curTrimmed.starts_with("~~~") ||
                curTrimmed.starts_with("$$") ||
                curTrimmed[0] == '#' ||
                curTrimmed[0] == '>' ||
                isHorizontalRule(curTrimmed) ||
                !extractLeadingHtmlBlockTag(curTrimmed).empty() ||
                isUnorderedListItem(lines[i], itemText) ||
                isOrderedListItem(lines[i], itemText)) {
                break;
            }
            if (!para.empty()) {
                para.push_back(' ');
            }
            para += curTrimmed;
            ++i;
        }
        out << "<p>" << renderInline(para) << "</p>\n";
    }

    return out.str();
}

ParsedContent MarkdownParser::parse(const std::filesystem::path& sourcePath,
                                    const std::filesystem::path& /*relativeOutputPath*/,
                                    const core::Config& /*config*/) const {
    const std::string raw = core::PathUtils::readFile(sourcePath);
    auto [meta, body] = FrontmatterParser::extract(raw);

    ParsedContent result;
    result.metadata = std::move(meta);
    result.htmlBody = convertToHtml(body);
    return result;
}

} // namespace wikib::parser
