/**
 * @file LatexTextUtils.cpp
 * @brief Implementación de las utilidades léxicas compartidas del subsistema LaTeX.
 */

#include "wikib/latex/LatexTextUtils.hpp"

#include "wikib/core/PathUtils.hpp"

#include <cctype>
#include <sstream>

namespace wikib::latex {

namespace {

bool isAsciiAlpha(char c) {
    return std::isalpha(static_cast<unsigned char>(c)) != 0;
}

bool startsWithCaseInsensitive(std::string_view text, std::string_view prefix) {
    if (text.size() < prefix.size()) {
        return false;
    }
    for (std::size_t i = 0; i < prefix.size(); ++i) {
        const char a = static_cast<char>(std::tolower(static_cast<unsigned char>(text[i])));
        const char b = static_cast<char>(std::tolower(static_cast<unsigned char>(prefix[i])));
        if (a != b) {
            return false;
        }
    }
    return true;
}

/// Parsea una línea buscando una directiva mágica `% !TEX [TS-]program = <motor>`.
std::optional<std::string> parseMagicProgramLine(std::string_view line) {
    std::size_t pos = LatexTextUtils::skipWhitespace(line, 0);
    if (pos >= line.size() || line[pos] != '%') {
        return std::nullopt;
    }
    pos = LatexTextUtils::skipWhitespace(line, pos + 1);
    if (!startsWithCaseInsensitive(line.substr(pos), "!TEX")) {
        return std::nullopt;
    }
    pos += 4;
    if (pos >= line.size() || std::isspace(static_cast<unsigned char>(line[pos])) == 0) {
        return std::nullopt;
    }
    pos = LatexTextUtils::skipWhitespace(line, pos);

    if (startsWithCaseInsensitive(line.substr(pos), "TS-program")) {
        pos += 10;
    } else if (startsWithCaseInsensitive(line.substr(pos), "program")) {
        pos += 7;
    } else {
        return std::nullopt;
    }

    pos = LatexTextUtils::skipWhitespace(line, pos);
    if (pos >= line.size() || line[pos] != '=') {
        return std::nullopt;
    }
    pos = LatexTextUtils::skipWhitespace(line, pos + 1);

    std::size_t end = pos;
    while (end < line.size() && (isAsciiAlpha(line[end]) || std::isdigit(static_cast<unsigned char>(line[end])))) {
        ++end;
    }
    if (end == pos) {
        return std::nullopt;
    }

    const std::string engine = core::PathUtils::toLower(line.substr(pos, end - pos));
    if (engine == "lualatex" || engine == "xelatex" || engine == "pdflatex") {
        return engine;
    }
    return std::nullopt;
}

} // namespace

bool LatexTextUtils::isEscaped(std::string_view text, std::size_t pos) {
    std::size_t backslashes = 0;
    while (pos > 0 && text[pos - 1] == '\\') {
        ++backslashes;
        --pos;
    }
    return (backslashes % 2) == 1;
}

std::size_t LatexTextUtils::findMatchingBrace(std::string_view text, std::size_t openPos) {
    if (openPos >= text.size() || text[openPos] != '{') {
        return std::string_view::npos;
    }
    int depth = 1;
    for (std::size_t i = openPos + 1; i < text.size(); ++i) {
        if ((text[i] == '{' || text[i] == '}') && isEscaped(text, i)) {
            continue;
        }
        if (text[i] == '{') {
            ++depth;
        } else if (text[i] == '}') {
            --depth;
            if (depth == 0) {
                return i;
            }
        }
    }
    return std::string_view::npos;
}

std::size_t LatexTextUtils::findMatchingBracket(std::string_view text, std::size_t openPos) {
    if (openPos >= text.size() || text[openPos] != '[') {
        return std::string_view::npos;
    }
    int depth = 1;
    for (std::size_t i = openPos + 1; i < text.size(); ++i) {
        if ((text[i] == '[' || text[i] == ']') && isEscaped(text, i)) {
            continue;
        }
        if (text[i] == '[') {
            ++depth;
        } else if (text[i] == ']') {
            --depth;
            if (depth == 0) {
                return i;
            }
        }
    }
    return std::string_view::npos;
}

std::size_t LatexTextUtils::skipWhitespace(std::string_view text, std::size_t pos) {
    while (pos < text.size() && std::isspace(static_cast<unsigned char>(text[pos]))) {
        ++pos;
    }
    return pos;
}

std::string LatexTextUtils::stripComments(std::string_view latexSource) {
    std::string out;
    out.reserve(latexSource.size());

    std::size_t pos = 0;
    while (pos < latexSource.size()) {
        const std::size_t lineEnd = latexSource.find('\n', pos);
        const bool hasNewline = (lineEnd != std::string_view::npos);
        const std::size_t end = hasNewline ? lineEnd : latexSource.size();
        const std::string_view line = latexSource.substr(pos, end - pos);

        std::size_t cut = line.size();
        for (std::size_t i = 0; i < line.size(); ++i) {
            if (line[i] == '%' && !isEscaped(line, i)) {
                cut = i;
                break;
            }
        }
        out.append(line.substr(0, cut));
        if (hasNewline) {
            out.push_back('\n');
            pos = lineEnd + 1;
        } else {
            break;
        }
    }
    return out;
}

std::string LatexTextUtils::cleanTitleText(std::string_view rawTitle) {
    std::string out;
    out.reserve(rawTitle.size());
    std::size_t i = 0;
    const std::size_t n = rawTitle.size();

    while (i < n) {
        if (rawTitle[i] == '\\' && i + 1 < n) {
            const char next = rawTitle[i + 1];
            // Saltos de línea \\ con * y [...] opcionales
            if (next == '\\') {
                i += 2;
                if (i < n && rawTitle[i] == '*') {
                    ++i;
                }
                i = skipWhitespace(rawTitle, i);
                if (i < n && rawTitle[i] == '[') {
                    const std::size_t closeBracket = findMatchingBracket(rawTitle, i);
                    if (closeBracket != std::string_view::npos) {
                        i = closeBracket + 1;
                    }
                }
                out.push_back(' ');
                continue;
            }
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
            if (isAsciiAlpha(next)) {
                std::size_t cmdEnd = i + 1;
                while (cmdEnd < n && isAsciiAlpha(rawTitle[cmdEnd])) {
                    ++cmdEnd;
                }
                const std::string_view cmd = rawTitle.substr(i + 1, cmdEnd - (i + 1));
                if (cmd == "textbf" || cmd == "emph" || cmd == "textit" ||
                    cmd == "texttt" || cmd == "underline") {
                    const std::size_t argPos = skipWhitespace(rawTitle, cmdEnd);
                    if (argPos < n && rawTitle[argPos] == '{') {
                        const std::size_t closeBrace = findMatchingBrace(rawTitle, argPos);
                        if (closeBrace != std::string_view::npos) {
                            out += cleanTitleText(rawTitle.substr(argPos + 1, closeBrace - argPos - 1));
                            i = closeBrace + 1;
                            continue;
                        }
                    }
                }
                out.append(rawTitle.substr(i, cmdEnd - i));
                i = cmdEnd;
                continue;
            }
        } else if (rawTitle[i] == '~') {
            out.push_back(' ');
            ++i;
            continue;
        }
        out.push_back(rawTitle[i]);
        ++i;
    }

    // Colapsar espacios consecutivos en uno solo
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

std::string LatexTextUtils::extractTitle(std::string_view latexSource) {
    const std::string clean = stripComments(latexSource);
    const std::string_view sv(clean);
    const std::string_view needle = "\\title";

    std::size_t pos = 0;
    while ((pos = sv.find(needle, pos)) != std::string_view::npos) {
        const std::size_t after = pos + needle.size();
        if (after < sv.size() && isAsciiAlpha(sv[after])) {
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

std::optional<std::string> LatexTextUtils::detectRequiredEngine(std::string_view latexSource) {
    // 1. Revisar las primeras 20 líneas (con comentarios intactos) buscando directivas mágicas
    std::istringstream in{std::string(latexSource)};
    std::string line;
    for (int lineNo = 0; lineNo < 20 && std::getline(in, line); ++lineNo) {
        if (auto magicEngine = parseMagicProgramLine(line)) {
            return magicEngine;
        }
    }

    // 2. Revisar el código sin comentarios buscando paquetes o primitivas exclusivas de motor
    const std::string clean = stripComments(latexSource);
    if (clean.find("luatexja") != std::string::npos ||
        clean.find("luacode") != std::string::npos ||
        clean.find("\\directlua") != std::string::npos ||
        clean.find("luatexbase") != std::string::npos) {
        return std::string("lualatex");
    }
    if (clean.find("xeCJK") != std::string::npos ||
        clean.find("xecjk") != std::string::npos ||
        clean.find("xltxtra") != std::string::npos ||
        clean.find("xunicode") != std::string::npos) {
        return std::string("xelatex");
    }
    if (clean.find("fontspec") != std::string::npos ||
        clean.find("polyglossia") != std::string::npos ||
        clean.find("unicode-math") != std::string::npos ||
        clean.find("\\setmainfont") != std::string::npos ||
        clean.find("\\setsansfont") != std::string::npos ||
        clean.find("\\setmonofont") != std::string::npos) {
        return std::string("unicode");
    }

    return std::nullopt;
}

bool LatexTextUtils::needsMultiplePasses(std::string_view latexSource) {
    return latexSource.find("\\tableofcontents") != std::string_view::npos ||
           latexSource.find("\\ref{") != std::string_view::npos ||
           latexSource.find("\\cite{") != std::string_view::npos ||
           latexSource.find("\\makeindex") != std::string_view::npos;
}

std::vector<std::string> LatexTextUtils::extractIncludeTargets(std::string_view uncommentedSource) {
    std::vector<std::string> targets;
    const std::size_t n = uncommentedSource.size();
    std::size_t i = 0;

    while (i < n) {
        const std::size_t slash = uncommentedSource.find('\\', i);
        if (slash == std::string_view::npos) {
            break;
        }
        std::size_t cmdEnd = slash + 1;
        while (cmdEnd < n && isAsciiAlpha(uncommentedSource[cmdEnd])) {
            ++cmdEnd;
        }
        const std::string_view cmd = uncommentedSource.substr(slash + 1, cmdEnd - (slash + 1));
        if (cmd == "input" || cmd == "include" || cmd == "subfile") {
            std::size_t pos = skipWhitespace(uncommentedSource, cmdEnd);
            if (pos < n && uncommentedSource[pos] == '[') {
                const std::size_t closeBracket = findMatchingBracket(uncommentedSource, pos);
                if (closeBracket != std::string_view::npos) {
                    pos = skipWhitespace(uncommentedSource, closeBracket + 1);
                }
            }
            if (pos < n && uncommentedSource[pos] == '{') {
                const std::size_t closeBrace = findMatchingBrace(uncommentedSource, pos);
                if (closeBrace != std::string_view::npos) {
                    const std::string target =
                        core::PathUtils::trim(uncommentedSource.substr(pos + 1, closeBrace - pos - 1));
                    if (!target.empty()) {
                        targets.push_back(target);
                    }
                    i = closeBrace + 1;
                    continue;
                }
            }
        }
        i = (cmdEnd > slash + 1) ? cmdEnd : (slash + 1);
    }

    return targets;
}

std::vector<std::string> LatexTextUtils::extractGraphicsTargets(std::string_view uncommentedSource) {
    std::vector<std::string> targets;
    const std::size_t n = uncommentedSource.size();
    std::size_t i = 0;

    while (i < n) {
        const std::size_t slash = uncommentedSource.find('\\', i);
        if (slash == std::string_view::npos) {
            break;
        }
        std::size_t cmdEnd = slash + 1;
        while (cmdEnd < n && isAsciiAlpha(uncommentedSource[cmdEnd])) {
            ++cmdEnd;
        }
        const std::string_view cmd = uncommentedSource.substr(slash + 1, cmdEnd - (slash + 1));
        if (cmd == "includegraphics") {
            std::size_t pos = skipWhitespace(uncommentedSource, cmdEnd);
            if (pos < n && uncommentedSource[pos] == '*') {
                pos = skipWhitespace(uncommentedSource, pos + 1);
            }
            if (pos < n && uncommentedSource[pos] == '[') {
                const std::size_t closeBracket = findMatchingBracket(uncommentedSource, pos);
                if (closeBracket != std::string_view::npos) {
                    pos = skipWhitespace(uncommentedSource, closeBracket + 1);
                }
            }
            if (pos < n && uncommentedSource[pos] == '{') {
                const std::size_t closeBrace = findMatchingBrace(uncommentedSource, pos);
                if (closeBrace != std::string_view::npos) {
                    const std::string target =
                        core::PathUtils::trim(uncommentedSource.substr(pos + 1, closeBrace - pos - 1));
                    if (!target.empty()) {
                        targets.push_back(target);
                    }
                    i = closeBrace + 1;
                    continue;
                }
            }
        }
        i = (cmdEnd > slash + 1) ? cmdEnd : (slash + 1);
    }

    return targets;
}

} // namespace wikib::latex
