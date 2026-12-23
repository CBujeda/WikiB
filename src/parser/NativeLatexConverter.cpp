#include "wikib/parser/NativeLatexConverter.hpp"

#include "wikib/core/PathUtils.hpp"
#include "wikib/parser/LatexIncludeResolver.hpp"

#include <cctype>
#include <sstream>
#include <string_view>
#include <vector>

namespace wikib::parser {

namespace {

bool isEscaped(std::string_view s, std::size_t pos) {
    std::size_t backslashes = 0;
    while (pos > 0 && s[pos - 1] == '\\') {
        ++backslashes;
        --pos;
    }
    return (backslashes % 2) == 1;
}

std::size_t findMatchingBrace(std::string_view s, std::size_t openPos) {
    if (openPos >= s.size() || s[openPos] != '{') {
        return std::string_view::npos;
    }
    int depth = 1;
    for (std::size_t i = openPos + 1; i < s.size(); ++i) {
        if ((s[i] == '{' || s[i] == '}') && isEscaped(s, i)) {
            continue;
        }
        if (s[i] == '{') {
            ++depth;
        } else if (s[i] == '}') {
            --depth;
            if (depth == 0) {
                return i;
            }
        }
    }
    return std::string_view::npos;
}

std::size_t findMatchingBracket(std::string_view s, std::size_t openPos) {
    if (openPos >= s.size() || s[openPos] != '[') {
        return std::string_view::npos;
    }
    int depth = 1;
    for (std::size_t i = openPos + 1; i < s.size(); ++i) {
        if ((s[i] == '[' || s[i] == ']') && isEscaped(s, i)) {
            continue;
        }
        if (s[i] == '[') {
            ++depth;
        } else if (s[i] == ']') {
            --depth;
            if (depth == 0) {
                return i;
            }
        }
    }
    return std::string_view::npos;
}

std::size_t skipWhitespace(std::string_view s, std::size_t pos) {
    while (pos < s.size() && std::isspace(static_cast<unsigned char>(s[pos]))) {
        ++pos;
    }
    return pos;
}

std::string stripComments(const std::string& src) {
    std::istringstream in(src);
    std::ostringstream out;
    std::string line;
    while (std::getline(in, line)) {
        for (std::size_t i = 0; i < line.size(); ++i) {
            if (line[i] == '%' && !isEscaped(line, i)) {
                line.erase(i);
                break;
            }
        }
        out << line << '\n';
    }
    return out.str();
}

std::string cleanTitleText(std::string_view raw) {
    std::string out;
    out.reserve(raw.size());
    std::size_t i = 0;
    const std::size_t n = raw.size();

    while (i < n) {
        if (raw[i] == '\\') {
            if (i + 1 < n && raw[i + 1] == '\\') {
                i += 2;
                if (i < n && raw[i] == '*') {
                    ++i;
                }
                i = skipWhitespace(raw, i);
                if (i < n && raw[i] == '[') {
                    const std::size_t closeBracket = findMatchingBracket(raw, i);
                    if (closeBracket != std::string_view::npos) {
                        i = closeBracket + 1;
                    }
                }
                out.push_back(' ');
                continue;
            }
            if (i + 1 < n) {
                const char next = raw[i + 1];
                if (next == '&' || next == '%' || next == '_' || next == '#') {
                    out.push_back(next);
                    i += 2;
                    continue;
                }
                if (next == ',' || next == ';' || next == ':' || next == ' ') {
                    out.push_back(' ');
                    i += 2;
                    continue;
                }
                if (std::isalpha(static_cast<unsigned char>(next))) {
                    std::size_t cmdEnd = i + 1;
                    while (cmdEnd < n && std::isalpha(static_cast<unsigned char>(raw[cmdEnd]))) {
                        ++cmdEnd;
                    }
                    const std::string_view cmd = raw.substr(i + 1, cmdEnd - (i + 1));
                    if (cmd == "textbf" || cmd == "emph" || cmd == "textit" ||
                        cmd == "texttt" || cmd == "underline") {
                        const std::size_t argPos = skipWhitespace(raw, cmdEnd);
                        if (argPos < n && raw[argPos] == '{') {
                            const std::size_t closeBrace = findMatchingBrace(raw, argPos);
                            if (closeBrace != std::string_view::npos) {
                                out += cleanTitleText(raw.substr(argPos + 1, closeBrace - argPos - 1));
                                i = closeBrace + 1;
                                continue;
                            }
                        }
                    }
                    out.append(raw.substr(i, cmdEnd - i));
                    i = cmdEnd;
                    continue;
                }
            }
        } else if (raw[i] == '~') {
            out.push_back(' ');
            ++i;
            continue;
        }
        out.push_back(raw[i]);
        ++i;
    }

    std::string collapsed;
    collapsed.reserve(out.size());
    bool prevSpace = false;
    for (char c : out) {
        if (std::isspace(static_cast<unsigned char>(c))) {
            if (!prevSpace) {
                collapsed.push_back(' ');
                prevSpace = true;
            }
        } else {
            collapsed.push_back(c);
            prevSpace = false;
        }
    }
    return core::PathUtils::trim(collapsed);
}

std::string extractTitleFromSource(const std::string& clean) {
    const std::string_view sv(clean);
    const std::string_view needle = "\\title";

    std::size_t pos = 0;
    while ((pos = sv.find(needle, pos)) != std::string_view::npos) {
        const std::size_t after = pos + needle.size();
        if (after < sv.size() && std::isalpha(static_cast<unsigned char>(sv[after]))) {
            pos = after;
            continue;
        }
        const std::size_t bracePos = skipWhitespace(sv, after);
        if (bracePos < sv.size() && sv[bracePos] == '{') {
            const std::size_t closeBrace = findMatchingBrace(sv, bracePos);
            if (closeBrace != std::string_view::npos) {
                return cleanTitleText(sv.substr(bracePos + 1, closeBrace - bracePos - 1));
            }
        }
        pos = after;
    }
    return {};
}

std::string escapeCharHtml(char c) {
    switch (c) {
        case '&':  return "&amp;";
        case '<':  return "&lt;";
        case '>':  return "&gt;";
        case '"':  return "&quot;";
        case '\'': return "&#39;";
        default:   return std::string(1, c);
    }
}

std::string convertInlineLatex(std::string_view text) {
    std::string result;
    result.reserve(text.size() + text.size() / 4);
    std::size_t i = 0;
    const std::size_t n = text.size();

    while (i < n) {
        // Preserve math blocks $$...$$ and $...$ for KaTeX
        if (text[i] == '$' && !isEscaped(text, i)) {
            if (i + 1 < n && text[i + 1] == '$') {
                std::size_t close = i + 2;
                while (close + 1 < n) {
                    if (text[close] == '$' && text[close + 1] == '$' && !isEscaped(text, close)) {
                        break;
                    }
                    ++close;
                }
                if (close + 1 < n && text[close] == '$' && text[close + 1] == '$') {
                    result.append(text.substr(i, close - i + 2));
                    i = close + 2;
                    continue;
                }
            } else {
                std::size_t close = i + 1;
                while (close < n && !(text[close] == '$' && !isEscaped(text, close))) {
                    ++close;
                }
                if (close < n) {
                    result.append(text.substr(i, close - i + 1));
                    i = close + 1;
                    continue;
                }
            }
        }

        // Typographic quotes
        if (text[i] == '`' && i + 1 < n && text[i + 1] == '`') {
            result += "\xE2\x80\x9C"; // “
            i += 2;
            continue;
        }
        if (text[i] == '\'' && i + 1 < n && text[i + 1] == '\'') {
            result += "\xE2\x80\x9D"; // ”
            i += 2;
            continue;
        }

        // Dashes
        if (text[i] == '-' && i + 2 < n && text[i + 1] == '-' && text[i + 2] == '-') {
            result += "\xE2\x80\x94"; // —
            i += 3;
            continue;
        }
        if (text[i] == '-' && i + 1 < n && text[i + 1] == '-') {
            result += "\xE2\x80\x93"; // –
            i += 2;
            continue;
        }

        // Non-breaking space
        if (text[i] == '~') {
            result += "&nbsp;";
            ++i;
            continue;
        }

        // Backslash commands and escapes
        if (text[i] == '\\' && i + 1 < n) {
            const char next = text[i + 1];

            // Line break \\ (with optional * and [...])
            if (next == '\\') {
                i += 2;
                if (i < n && text[i] == '*') {
                    ++i;
                }
                const std::size_t afterWs = skipWhitespace(text, i);
                if (afterWs < n && text[afterWs] == '[') {
                    const std::size_t closeBracket = findMatchingBracket(text, afterWs);
                    if (closeBracket != std::string_view::npos) {
                        i = closeBracket + 1;
                    }
                }
                result += "<br>";
                continue;
            }

            // Thin and explicit spaces
            if (next == ',') {
                result += "&#8201;";
                i += 2;
                continue;
            }
            if (next == ';' || next == ':' || next == ' ') {
                result.push_back(' ');
                i += 2;
                continue;
            }

            // Escaped punctuation/symbols
            if (next == '%') { result.push_back('%'); i += 2; continue; }
            if (next == '_') { result.push_back('_'); i += 2; continue; }
            if (next == '&') { result += "&amp;"; i += 2; continue; }
            if (next == '#') { result.push_back('#'); i += 2; continue; }
            if (next == '$') { result.push_back('$'); i += 2; continue; }
            if (next == '{') { result.push_back('{'); i += 2; continue; }
            if (next == '}') { result.push_back('}'); i += 2; continue; }

            if (std::isalpha(static_cast<unsigned char>(next))) {
                std::size_t cmdEnd = i + 1;
                while (cmdEnd < n && std::isalpha(static_cast<unsigned char>(text[cmdEnd]))) {
                    ++cmdEnd;
                }
                const std::string_view cmd = text.substr(i + 1, cmdEnd - (i + 1));

                auto readBraceArg = [&](std::size_t startPos, std::string_view& outArg, std::size_t& outAfter) {
                    const std::size_t bracePos = skipWhitespace(text, startPos);
                    if (bracePos < n && text[bracePos] == '{') {
                        const std::size_t closeBrace = findMatchingBrace(text, bracePos);
                        if (closeBrace != std::string_view::npos) {
                            outArg = text.substr(bracePos + 1, closeBrace - bracePos - 1);
                            outAfter = closeBrace + 1;
                            return true;
                        }
                    }
                    return false;
                };

                if (cmd == "textbf" || cmd == "textit" || cmd == "emph" ||
                    cmd == "texttt" || cmd == "underline") {
                    std::string_view arg;
                    std::size_t after = cmdEnd;
                    if (readBraceArg(cmdEnd, arg, after)) {
                        const char* tag = "em";
                        if (cmd == "textbf") tag = "strong";
                        else if (cmd == "texttt") tag = "code";
                        else if (cmd == "underline") tag = "u";
                        result += "<";
                        result += tag;
                        result += ">";
                        result += convertInlineLatex(arg);
                        result += "</";
                        result += tag;
                        result += ">";
                        i = after;
                        continue;
                    }
                } else if (cmd == "url") {
                    std::string_view arg;
                    std::size_t after = cmdEnd;
                    if (readBraceArg(cmdEnd, arg, after)) {
                        const std::string safeUrl = core::PathUtils::escapeHtml(arg);
                        result += "<a href=\"" + safeUrl + "\">" + safeUrl + "</a>";
                        i = after;
                        continue;
                    }
                } else if (cmd == "href") {
                    std::string_view urlArg;
                    std::size_t afterFirst = cmdEnd;
                    if (readBraceArg(cmdEnd, urlArg, afterFirst)) {
                        std::string_view labelArg;
                        std::size_t afterSecond = afterFirst;
                        if (readBraceArg(afterFirst, labelArg, afterSecond)) {
                            const std::string safeUrl = core::PathUtils::escapeHtml(urlArg);
                            result += "<a href=\"" + safeUrl + "\">" + convertInlineLatex(labelArg) + "</a>";
                            i = afterSecond;
                            continue;
                        }
                    }
                } else if (cmd == "includegraphics") {
                    std::size_t pos = skipWhitespace(text, cmdEnd);
                    if (pos < n && text[pos] == '[') {
                        const std::size_t closeBracket = findMatchingBracket(text, pos);
                        if (closeBracket != std::string_view::npos) {
                            pos = closeBracket + 1;
                        }
                    }
                    std::string_view pathArg;
                    std::size_t after = pos;
                    if (readBraceArg(pos, pathArg, after)) {
                        const std::string safePath = core::PathUtils::escapeHtml(pathArg);
                        result += "<figure><img src=\"" + safePath + "\" alt=\"" + safePath + "\"></figure>";
                        i = after;
                        continue;
                    }
                } else if (cmd == "label" || cmd == "ref" || cmd == "cite") {
                    std::size_t pos = skipWhitespace(text, cmdEnd);
                    if (pos < n && text[pos] == '[') {
                        const std::size_t closeBracket = findMatchingBracket(text, pos);
                        if (closeBracket != std::string_view::npos) {
                            pos = closeBracket + 1;
                        }
                    }
                    std::string_view ignored;
                    std::size_t after = pos;
                    if (readBraceArg(pos, ignored, after)) {
                        i = after;
                        continue;
                    }
                }

                // Unknown command: emit escaped verbatim
                result += core::PathUtils::escapeHtml(text.substr(i, cmdEnd - i));
                i = cmdEnd;
                continue;
            }
        }

        result += escapeCharHtml(text[i]);
        ++i;
    }

    return result;
}

bool matchHeading(std::string_view trimmed, int& level, std::string_view& headingText) {
    static const std::pair<std::string_view, int> headings[] = {
        {"\\subsubsection", 4},
        {"\\subsection", 3},
        {"\\section", 2},
        {"\\chapter", 2}
    };

    for (const auto& [cmd, lvl] : headings) {
        if (!trimmed.starts_with(cmd)) {
            continue;
        }
        std::size_t pos = cmd.size();
        if (pos < trimmed.size() && std::isalpha(static_cast<unsigned char>(trimmed[pos]))) {
            continue;
        }
        if (pos < trimmed.size() && trimmed[pos] == '*') {
            ++pos;
        }
        pos = skipWhitespace(trimmed, pos);
        if (pos < trimmed.size() && trimmed[pos] == '[') {
            const std::size_t closeBracket = findMatchingBracket(trimmed, pos);
            if (closeBracket == std::string_view::npos) {
                return false;
            }
            pos = skipWhitespace(trimmed, closeBracket + 1);
        }
        if (pos < trimmed.size() && trimmed[pos] == '{') {
            const std::size_t closeBrace = findMatchingBrace(trimmed, pos);
            if (closeBrace != std::string_view::npos) {
                level = lvl;
                headingText = trimmed.substr(pos + 1, closeBrace - pos - 1);
                return true;
            }
        }
    }
    return false;
}

std::string stripTabularRules(std::string_view row, bool& sawRuleBeforeContent, bool& sawRuleAfterContent) {
    std::string cleaned;
    cleaned.reserve(row.size());
    bool hasContent = false;
    sawRuleBeforeContent = false;
    sawRuleAfterContent = false;

    std::size_t i = 0;
    const std::size_t n = row.size();
    while (i < n) {
        if (row[i] == '\\' && i + 1 < n && std::isalpha(static_cast<unsigned char>(row[i + 1]))) {
            std::size_t cmdEnd = i + 1;
            while (cmdEnd < n && std::isalpha(static_cast<unsigned char>(row[cmdEnd]))) {
                ++cmdEnd;
            }
            const std::string_view cmd = row.substr(i + 1, cmdEnd - (i + 1));
            if (cmd == "toprule" || cmd == "midrule" || cmd == "bottomrule" || cmd == "hline" ||
                cmd == "cline" || cmd == "cmidrule" || cmd == "addlinespace") {
                const bool isSeparator = (cmd == "midrule" || cmd == "hline");
                if (isSeparator) {
                    if (!hasContent) {
                        sawRuleBeforeContent = true;
                    } else {
                        sawRuleAfterContent = true;
                    }
                }
                std::size_t pos = skipWhitespace(row, cmdEnd);
                // Optional (...) trim spec for \cmidrule(lr){...}
                if (cmd == "cmidrule" && pos < n && row[pos] == '(') {
                    const std::size_t closeParen = row.find(')', pos + 1);
                    if (closeParen != std::string_view::npos) {
                        pos = skipWhitespace(row, closeParen + 1);
                    }
                }
                // Optional [...] thickness/space spec
                if (pos < n && row[pos] == '[') {
                    const std::size_t closeBracket = findMatchingBracket(row, pos);
                    if (closeBracket != std::string_view::npos) {
                        pos = skipWhitespace(row, closeBracket + 1);
                    }
                }
                // Required {...} column range for \cline and \cmidrule
                if ((cmd == "cline" || cmd == "cmidrule") && pos < n && row[pos] == '{') {
                    const std::size_t closeBrace = findMatchingBrace(row, pos);
                    if (closeBrace != std::string_view::npos) {
                        pos = closeBrace + 1;
                    }
                }
                i = pos;
                continue;
            }
        }
        if (!std::isspace(static_cast<unsigned char>(row[i]))) {
            hasContent = true;
        }
        cleaned.push_back(row[i]);
        ++i;
    }
    return core::PathUtils::trim(cleaned);
}

std::vector<std::string> splitTabularRows(std::string_view body) {
    std::vector<std::string> rows;
    int braceDepth = 0;
    bool inMath = false;
    std::size_t start = 0;
    std::size_t i = 0;
    const std::size_t n = body.size();

    while (i < n) {
        if (body[i] == '$' && !isEscaped(body, i)) {
            inMath = !inMath;
            ++i;
            continue;
        }
        if (!inMath && !isEscaped(body, i)) {
            if (body[i] == '{') {
                ++braceDepth;
            } else if (body[i] == '}' && braceDepth > 0) {
                --braceDepth;
            } else if (braceDepth == 0 && body[i] == '\\' && i + 1 < n && body[i + 1] == '\\') {
                rows.emplace_back(body.substr(start, i - start));
                i += 2;
                if (i < n && body[i] == '*') {
                    ++i;
                }
                const std::size_t afterWs = skipWhitespace(body, i);
                if (afterWs < n && body[afterWs] == '[') {
                    const std::size_t closeBracket = findMatchingBracket(body, afterWs);
                    if (closeBracket != std::string_view::npos) {
                        i = closeBracket + 1;
                    }
                }
                start = i;
                continue;
            }
        }
        ++i;
    }
    if (start < n) {
        rows.emplace_back(body.substr(start));
    }
    return rows;
}

std::vector<std::string> splitTabularCells(std::string_view row) {
    std::vector<std::string> cells;
    int braceDepth = 0;
    bool inMath = false;
    std::size_t start = 0;

    for (std::size_t i = 0; i < row.size(); ++i) {
        if (row[i] == '$' && !isEscaped(row, i)) {
            inMath = !inMath;
            continue;
        }
        if (!inMath && !isEscaped(row, i)) {
            if (row[i] == '{') {
                ++braceDepth;
            } else if (row[i] == '}' && braceDepth > 0) {
                --braceDepth;
            } else if (braceDepth == 0 && row[i] == '&') {
                cells.push_back(core::PathUtils::trim(row.substr(start, i - start)));
                start = i + 1;
            }
        }
    }
    cells.push_back(core::PathUtils::trim(row.substr(start)));
    return cells;
}

bool isWrappedInTextbf(std::string_view cell) {
    const std::string_view trimmed = cell;
    if (!trimmed.starts_with("\\textbf")) {
        return false;
    }
    const std::size_t pos = skipWhitespace(trimmed, 7);
    if (pos >= trimmed.size() || trimmed[pos] != '{') {
        return false;
    }
    const std::size_t closeBrace = findMatchingBrace(trimmed, pos);
    return closeBrace == trimmed.size() - 1;
}

std::string renderTabular(std::string_view rawAfterBegin, bool hasWidthArg) {
    std::size_t pos = skipWhitespace(rawAfterBegin, 0);

    // tabular* and tabularx take a mandatory width argument {width}
    if (hasWidthArg && pos < rawAfterBegin.size() && rawAfterBegin[pos] == '{') {
        const std::size_t closeWidth = findMatchingBrace(rawAfterBegin, pos);
        if (closeWidth != std::string_view::npos) {
            pos = skipWhitespace(rawAfterBegin, closeWidth + 1);
        }
    }

    // Optional alignment specifier [t|c|b]
    if (pos < rawAfterBegin.size() && rawAfterBegin[pos] == '[') {
        const std::size_t closeOpt = findMatchingBracket(rawAfterBegin, pos);
        if (closeOpt != std::string_view::npos) {
            pos = skipWhitespace(rawAfterBegin, closeOpt + 1);
        }
    }

    // Mandatory column specification {colspec}
    if (pos < rawAfterBegin.size() && rawAfterBegin[pos] == '{') {
        const std::size_t closeSpec = findMatchingBrace(rawAfterBegin, pos);
        if (closeSpec != std::string_view::npos) {
            pos = closeSpec + 1;
        }
    }

    const std::string_view tableBody = rawAfterBegin.substr(pos);
    const auto rawRows = splitTabularRows(tableBody);

    std::vector<std::vector<std::string>> rows;
    bool hasHeaderSeparator = false;
    bool pendingSeparator = false;

    for (const auto& rawRow : rawRows) {
        bool sawBefore = false;
        bool sawAfter = false;
        const std::string cleaned = stripTabularRules(rawRow, sawBefore, sawAfter);

        if (sawBefore && !rows.empty()) {
            pendingSeparator = true;
        }
        if (!cleaned.empty()) {
            if (pendingSeparator && rows.size() == 1) {
                hasHeaderSeparator = true;
            }
            pendingSeparator = false;
            rows.push_back(splitTabularCells(cleaned));
        }
        if (sawAfter && !rows.empty()) {
            pendingSeparator = true;
        }
    }

    if (rows.empty()) {
        return {};
    }

    bool useHeaderRow = hasHeaderSeparator;
    if (!useHeaderRow && rows.size() >= 2 && !rows[0].empty()) {
        bool allBold = true;
        for (const auto& cell : rows[0]) {
            if (!cell.empty() && !isWrappedInTextbf(cell)) {
                allBold = false;
                break;
            }
        }
        useHeaderRow = allBold;
    }

    std::ostringstream out;
    out << "<table>\n";
    std::size_t bodyStart = 0;
    if (useHeaderRow) {
        out << "<thead>\n<tr>";
        for (const auto& cell : rows[0]) {
            out << "<th>" << convertInlineLatex(cell) << "</th>";
        }
        out << "</tr>\n</thead>\n";
        bodyStart = 1;
    }
    if (bodyStart < rows.size()) {
        out << "<tbody>\n";
        for (std::size_t r = bodyStart; r < rows.size(); ++r) {
            out << "<tr>";
            for (const auto& cell : rows[r]) {
                out << "<td>" << convertInlineLatex(cell) << "</td>";
            }
            out << "</tr>\n";
        }
        out << "</tbody>\n";
    }
    out << "</table>\n";
    return out.str();
}

bool startsWithListBegin(std::string_view trimmed, std::string_view& outTag) {
    if (trimmed.starts_with("\\begin{itemize}")) {
        outTag = "ul";
        return true;
    }
    if (trimmed.starts_with("\\begin{enumerate}")) {
        outTag = "ol";
        return true;
    }
    return false;
}

bool startsWithListEnd(std::string_view trimmed, std::string_view& outTag) {
    if (trimmed.starts_with("\\end{itemize}")) {
        outTag = "ul";
        return true;
    }
    if (trimmed.starts_with("\\end{enumerate}")) {
        outTag = "ol";
        return true;
    }
    return false;
}

bool startsWithTabularBegin(std::string_view trimmed,
                            std::string_view& outEndTag,
                            bool& outHasWidthArg,
                            std::size_t& outBeginLen) {
    if (trimmed.starts_with("\\begin{tabularx}")) {
        outEndTag = "\\end{tabularx}";
        outHasWidthArg = true;
        outBeginLen = std::string_view("\\begin{tabularx}").size();
        return true;
    }
    if (trimmed.starts_with("\\begin{tabular*}")) {
        outEndTag = "\\end{tabular*}";
        outHasWidthArg = true;
        outBeginLen = std::string_view("\\begin{tabular*}").size();
        return true;
    }
    if (trimmed.starts_with("\\begin{tabular}")) {
        outEndTag = "\\end{tabular}";
        outHasWidthArg = false;
        outBeginLen = std::string_view("\\begin{tabular}").size();
        return true;
    }
    return false;
}

} // namespace

ParsedContent NativeLatexConverter::convertFile(const std::filesystem::path& rootTexPath) {
    const std::string expanded = LatexIncludeResolver::resolve(rootTexPath);
    return convertSource(expanded);
}

ParsedContent NativeLatexConverter::convertSource(const std::string& latexSource) {
    ParsedContent result;
    const std::string clean = stripComments(latexSource);

    result.metadata.title = extractTitleFromSource(clean);

    // Extract body between \begin{document} and \end{document} if present
    std::string body = clean;
    const std::size_t docStart = clean.find("\\begin{document}");
    if (docStart != std::string::npos) {
        const std::size_t bodyBegin = docStart + std::string("\\begin{document}").size();
        const std::size_t docEnd = clean.find("\\end{document}", bodyBegin);
        body = (docEnd != std::string::npos)
                   ? clean.substr(bodyBegin, docEnd - bodyBegin)
                   : clean.substr(bodyBegin);
    }

    struct ListState {
        std::string tag;
        bool itemOpen = false;
    };

    std::istringstream in(body);
    std::ostringstream out;
    std::string line;

    bool inVerbatim = false;
    bool inMathEnv = false;
    bool inTabular = false;
    bool tabularHasWidthArg = false;
    std::string tabularEndTag;
    std::string tabularBuffer;
    std::vector<ListState> listStack;
    std::string paragraph;

    auto flushParagraph = [&]() {
        const std::string trimmed = core::PathUtils::trim(paragraph);
        if (!trimmed.empty()) {
            if (!listStack.empty() && listStack.back().itemOpen) {
                out << ' ' << convertInlineLatex(trimmed);
            } else {
                out << "<p>" << convertInlineLatex(trimmed) << "</p>\n";
            }
        }
        paragraph.clear();
    };

    while (std::getline(in, line)) {
        std::string trimmed = core::PathUtils::trim(line);

        if (inVerbatim) {
            if (trimmed.find("\\end{verbatim}") != std::string::npos ||
                trimmed.find("\\end{lstlisting}") != std::string::npos) {
                out << "</code></pre>\n";
                inVerbatim = false;
            } else {
                out << core::PathUtils::escapeHtml(line) << '\n';
            }
            continue;
        }

        if (inMathEnv) {
            if (trimmed.find("\\end{equation") != std::string::npos ||
                trimmed.find("\\end{align") != std::string::npos ||
                trimmed == "\\]") {
                out << "$$\n";
                inMathEnv = false;
            } else {
                out << line << '\n';
            }
            continue;
        }

        if (inTabular) {
            const std::size_t endPos = trimmed.find(tabularEndTag);
            if (endPos != std::string::npos) {
                tabularBuffer.append(trimmed.substr(0, endPos));
                tabularBuffer.push_back('\n');
                out << renderTabular(tabularBuffer, tabularHasWidthArg);
                tabularBuffer.clear();
                inTabular = false;
            } else {
                tabularBuffer.append(line);
                tabularBuffer.push_back('\n');
            }
            continue;
        }

        if (trimmed.empty()) {
            flushParagraph();
            continue;
        }

        // Ignore structural commands handled by the wiki layout
        if (trimmed == "\\maketitle" || trimmed == "\\tableofcontents" ||
            trimmed == "\\newpage" || trimmed == "\\clearpage" ||
            trimmed.starts_with("\\bibliographystyle") || trimmed.starts_with("\\bibliography")) {
            flushParagraph();
            continue;
        }

        // Code environments
        if (trimmed.starts_with("\\begin{verbatim}") || trimmed.starts_with("\\begin{lstlisting}")) {
            flushParagraph();
            out << "<pre><code>";
            inVerbatim = true;
            continue;
        }

        // Display math environments
        if (trimmed.starts_with("\\begin{equation") || trimmed.starts_with("\\begin{align") || trimmed == "\\[") {
            flushParagraph();
            out << "$$\n";
            inMathEnv = true;
            continue;
        }

        // Tabular environments
        std::string_view tabEnd;
        bool tabHasWidth = false;
        std::size_t tabBeginLen = 0;
        if (startsWithTabularBegin(trimmed, tabEnd, tabHasWidth, tabBeginLen)) {
            flushParagraph();
            const std::string_view afterBegin = std::string_view(trimmed).substr(tabBeginLen);
            const std::size_t sameLineEnd = afterBegin.find(tabEnd);
            if (sameLineEnd != std::string_view::npos) {
                out << renderTabular(afterBegin.substr(0, sameLineEnd), tabHasWidth);
            } else {
                inTabular = true;
                tabularHasWidthArg = tabHasWidth;
                tabularEndTag = std::string(tabEnd);
                tabularBuffer = std::string(afterBegin);
                tabularBuffer.push_back('\n');
            }
            continue;
        }

        // Quote / quotation environments
        if (trimmed.starts_with("\\begin{quote}") || trimmed.starts_with("\\begin{quotation}")) {
            flushParagraph();
            const std::size_t prefixLen = trimmed.starts_with("\\begin{quotation}")
                                              ? std::string_view("\\begin{quotation}").size()
                                              : std::string_view("\\begin{quote}").size();
            out << "<blockquote>\n";
            const std::string rest = core::PathUtils::trim(trimmed.substr(prefixLen));
            if (!rest.empty()) {
                paragraph = rest;
            }
            continue;
        }
        if (trimmed.starts_with("\\end{quote}") || trimmed.starts_with("\\end{quotation}")) {
            flushParagraph();
            out << "</blockquote>\n";
            continue;
        }

        // Nested lists (itemize / enumerate)
        std::string_view listTagView;
        if (startsWithListBegin(trimmed, listTagView)) {
            flushParagraph();
            if (!listStack.empty() && listStack.back().itemOpen) {
                out << '\n';
            }
            out << "<" << listTagView << ">\n";
            listStack.push_back({std::string(listTagView), false});
            continue;
        }
        if (startsWithListEnd(trimmed, listTagView)) {
            flushParagraph();
            if (!listStack.empty()) {
                if (listStack.back().itemOpen) {
                    out << "</li>\n";
                }
                out << "</" << listStack.back().tag << ">\n";
                listStack.pop_back();
            }
            continue;
        }
        if (!listStack.empty() && trimmed.starts_with("\\item") &&
            (trimmed.size() == 5 || !std::isalpha(static_cast<unsigned char>(trimmed[5])))) {
            flushParagraph();
            if (listStack.back().itemOpen) {
                out << "</li>\n";
            }
            std::size_t pos = skipWhitespace(trimmed, 5);
            out << "  <li>";
            if (pos < trimmed.size() && trimmed[pos] == '[') {
                const std::size_t closeBracket = findMatchingBracket(trimmed, pos);
                if (closeBracket != std::string_view::npos) {
                    const std::string_view label = std::string_view(trimmed).substr(pos + 1, closeBracket - pos - 1);
                    out << "<strong>" << convertInlineLatex(label) << "</strong>";
                    pos = skipWhitespace(trimmed, closeBracket + 1);
                    if (pos < trimmed.size()) {
                        out << ' ';
                    }
                }
            }
            const std::string_view itemContent = std::string_view(trimmed).substr(pos);
            out << convertInlineLatex(itemContent);
            listStack.back().itemOpen = true;
            continue;
        }

        // Headings
        int headingLevel = 2;
        std::string_view headingText;
        if (matchHeading(trimmed, headingLevel, headingText)) {
            flushParagraph();
            out << "<h" << headingLevel << ">" << convertInlineLatex(headingText) << "</h" << headingLevel << ">\n";
            continue;
        }

        // Skip figure/table/center wrapper commands while letting inner content pass
        if (trimmed.starts_with("\\begin{figure") || trimmed.starts_with("\\end{figure") ||
            trimmed.starts_with("\\begin{table") || trimmed.starts_with("\\end{table") ||
            trimmed == "\\centering" || trimmed == "\\begin{center}" || trimmed == "\\end{center}") {
            continue;
        }
        if (trimmed.starts_with("\\caption{") && trimmed.back() == '}') {
            const std::size_t closeBrace = findMatchingBrace(trimmed, 8);
            if (closeBrace == trimmed.size() - 1) {
                const std::string_view cap = std::string_view(trimmed).substr(9, closeBrace - 9);
                out << "<figcaption>" << convertInlineLatex(cap) << "</figcaption>\n";
                continue;
            }
        }

        if (!paragraph.empty()) {
            paragraph.push_back(' ');
        }
        paragraph += trimmed;
    }

    flushParagraph();
    while (!listStack.empty()) {
        if (listStack.back().itemOpen) {
            out << "</li>\n";
        }
        out << "</" << listStack.back().tag << ">\n";
        listStack.pop_back();
    }
    if (inTabular && !tabularBuffer.empty()) {
        out << renderTabular(tabularBuffer, tabularHasWidthArg);
    }

    result.htmlBody = out.str();
    return result;
}

} // namespace wikib::parser
