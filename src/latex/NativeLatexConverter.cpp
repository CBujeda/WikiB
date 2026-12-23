/**
 * @file NativeLatexConverter.cpp
 * @brief Implementación del conversor nativo de LaTeX a HTML en C++20.
 */

#include "wikib/latex/NativeLatexConverter.hpp"

#include "wikib/core/PathUtils.hpp"
#include "wikib/latex/LatexIncludeResolver.hpp"
#include "wikib/latex/LatexTableRenderer.hpp"
#include "wikib/latex/LatexTextUtils.hpp"

#include <cctype>
#include <sstream>
#include <utility>
#include <vector>

namespace wikib::latex {

namespace {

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

/// Reconoce `\chapter`, `\section`, `\subsection` y `\subsubsection` con `*` y `[título corto]` opcionales.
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
        pos = LatexTextUtils::skipWhitespace(trimmed, pos);
        if (pos < trimmed.size() && trimmed[pos] == '[') {
            const std::size_t closeBracket = LatexTextUtils::findMatchingBracket(trimmed, pos);
            if (closeBracket == std::string_view::npos) {
                return false;
            }
            pos = LatexTextUtils::skipWhitespace(trimmed, closeBracket + 1);
        }
        if (pos < trimmed.size() && trimmed[pos] == '{') {
            const std::size_t closeBrace = LatexTextUtils::findMatchingBrace(trimmed, pos);
            if (closeBrace != std::string_view::npos) {
                level = lvl;
                headingText = trimmed.substr(pos + 1, closeBrace - pos - 1);
                return true;
            }
        }
    }
    return false;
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

} // namespace

std::string NativeLatexConverter::convertInline(std::string_view text) {
    std::string result;
    result.reserve(text.size() + text.size() / 4);
    std::size_t i = 0;
    const std::size_t n = text.size();

    while (i < n) {
        // Preservar bloques matemáticos $$...$$ y $...$ intactos para KaTeX
        if (text[i] == '$' && !LatexTextUtils::isEscaped(text, i)) {
            if (i + 1 < n && text[i + 1] == '$') {
                std::size_t close = i + 2;
                while (close + 1 < n) {
                    if (text[close] == '$' && text[close + 1] == '$' && !LatexTextUtils::isEscaped(text, close)) {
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
                while (close < n && !(text[close] == '$' && !LatexTextUtils::isEscaped(text, close))) {
                    ++close;
                }
                if (close < n) {
                    result.append(text.substr(i, close - i + 1));
                    i = close + 1;
                    continue;
                }
            }
        }

        // Comillas tipográficas LaTeX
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

        // Rayas y semirrayas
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

        // Espacio irrompible
        if (text[i] == '~') {
            result += "&nbsp;";
            ++i;
            continue;
        }

        // Secuencias con barra invertida
        if (text[i] == '\\' && i + 1 < n) {
            const char next = text[i + 1];

            // Salto de línea \\ (con * y [...] opcionales)
            if (next == '\\') {
                i += 2;
                if (i < n && text[i] == '*') {
                    ++i;
                }
                const std::size_t afterWs = LatexTextUtils::skipWhitespace(text, i);
                if (afterWs < n && text[afterWs] == '[') {
                    const std::size_t closeBracket = LatexTextUtils::findMatchingBracket(text, afterWs);
                    if (closeBracket != std::string_view::npos) {
                        i = closeBracket + 1;
                    }
                }
                result += "<br>";
                continue;
            }

            // Espaciado fino y explícito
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

            // Caracteres escapados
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
                    const std::size_t bracePos = LatexTextUtils::skipWhitespace(text, startPos);
                    if (bracePos < n && text[bracePos] == '{') {
                        const std::size_t closeBrace = LatexTextUtils::findMatchingBrace(text, bracePos);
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
                        result += convertInline(arg);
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
                            result += "<a href=\"" + safeUrl + "\">" + convertInline(labelArg) + "</a>";
                            i = afterSecond;
                            continue;
                        }
                    }
                } else if (cmd == "includegraphics") {
                    std::size_t pos = LatexTextUtils::skipWhitespace(text, cmdEnd);
                    if (pos < n && text[pos] == '[') {
                        const std::size_t closeBracket = LatexTextUtils::findMatchingBracket(text, pos);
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
                    std::size_t pos = LatexTextUtils::skipWhitespace(text, cmdEnd);
                    if (pos < n && text[pos] == '[') {
                        const std::size_t closeBracket = LatexTextUtils::findMatchingBracket(text, pos);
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

                // Comando no reconocido: se emite escapado literalmente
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

parser::ParsedContent NativeLatexConverter::convertFile(const std::filesystem::path& rootTexPath) {
    const std::string expanded = LatexIncludeResolver::resolve(rootTexPath);
    return convertSource(expanded);
}

parser::ParsedContent NativeLatexConverter::convertSource(const std::string& latexSource) {
    parser::ParsedContent result;
    const std::string clean = LatexTextUtils::stripComments(latexSource);

    result.metadata.title = LatexTextUtils::extractTitle(clean);

    // Extraer el cuerpo entre \begin{document} y \end{document} si existe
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
                out << ' ' << convertInline(trimmed);
            } else {
                out << "<p>" << convertInline(trimmed) << "</p>\n";
            }
        }
        paragraph.clear();
    };

    const LatexTableRenderer::InlineRenderer inlineCallback = [](std::string_view cell) {
        return NativeLatexConverter::convertInline(cell);
    };

    while (std::getline(in, line)) {
        const std::string trimmed = core::PathUtils::trim(line);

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
                out << LatexTableRenderer::render(tabularBuffer, tabularHasWidthArg, inlineCallback);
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

        // Ignorar comandos estructurales gestionados por la plantilla de la wiki
        if (trimmed == "\\maketitle" || trimmed == "\\tableofcontents" ||
            trimmed == "\\newpage" || trimmed == "\\clearpage" ||
            trimmed.starts_with("\\bibliographystyle") || trimmed.starts_with("\\bibliography")) {
            flushParagraph();
            continue;
        }

        // Entornos de código
        if (trimmed.starts_with("\\begin{verbatim}") || trimmed.starts_with("\\begin{lstlisting}")) {
            flushParagraph();
            out << "<pre><code>";
            inVerbatim = true;
            continue;
        }

        // Entornos matemáticos en bloque
        if (trimmed.starts_with("\\begin{equation") || trimmed.starts_with("\\begin{align") || trimmed == "\\[") {
            flushParagraph();
            out << "$$\n";
            inMathEnv = true;
            continue;
        }

        // Entornos tabulares
        std::string_view tabEnd;
        bool tabHasWidth = false;
        std::size_t tabBeginLen = 0;
        if (LatexTableRenderer::startsWithTabularBegin(trimmed, tabEnd, tabHasWidth, tabBeginLen)) {
            flushParagraph();
            const std::string_view afterBegin = std::string_view(trimmed).substr(tabBeginLen);
            const std::size_t sameLineEnd = afterBegin.find(tabEnd);
            if (sameLineEnd != std::string_view::npos) {
                out << LatexTableRenderer::render(afterBegin.substr(0, sameLineEnd), tabHasWidth, inlineCallback);
            } else {
                inTabular = true;
                tabularHasWidthArg = tabHasWidth;
                tabularEndTag = std::string(tabEnd);
                tabularBuffer = std::string(afterBegin);
                tabularBuffer.push_back('\n');
            }
            continue;
        }

        // Entornos de cita (quote / quotation)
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

        // Listas anidadas (itemize / enumerate) gestionadas con pila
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
            std::size_t pos = LatexTextUtils::skipWhitespace(trimmed, 5);
            out << "  <li>";
            if (pos < trimmed.size() && trimmed[pos] == '[') {
                const std::size_t closeBracket = LatexTextUtils::findMatchingBracket(trimmed, pos);
                if (closeBracket != std::string_view::npos) {
                    const std::string_view label = std::string_view(trimmed).substr(pos + 1, closeBracket - pos - 1);
                    out << "<strong>" << convertInline(label) << "</strong>";
                    pos = LatexTextUtils::skipWhitespace(trimmed, closeBracket + 1);
                    if (pos < trimmed.size()) {
                        out << ' ';
                    }
                }
            }
            const std::string_view itemContent = std::string_view(trimmed).substr(pos);
            out << convertInline(itemContent);
            listStack.back().itemOpen = true;
            continue;
        }

        // Encabezados
        int headingLevel = 2;
        std::string_view headingText;
        if (matchHeading(trimmed, headingLevel, headingText)) {
            flushParagraph();
            out << "<h" << headingLevel << ">" << convertInline(headingText) << "</h" << headingLevel << ">\n";
            continue;
        }

        // Omitir wrappers de figure/table/center manteniendo su contenido interno
        if (trimmed.starts_with("\\begin{figure") || trimmed.starts_with("\\end{figure") ||
            trimmed.starts_with("\\begin{table") || trimmed.starts_with("\\end{table") ||
            trimmed == "\\centering" || trimmed == "\\begin{center}" || trimmed == "\\end{center}") {
            continue;
        }
        if (trimmed.starts_with("\\caption{") && trimmed.back() == '}') {
            const std::size_t closeBrace = LatexTextUtils::findMatchingBrace(trimmed, 8);
            if (closeBrace == trimmed.size() - 1) {
                const std::string_view cap = std::string_view(trimmed).substr(9, closeBrace - 9);
                out << "<figcaption>" << convertInline(cap) << "</figcaption>\n";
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
        out << LatexTableRenderer::render(tabularBuffer, tabularHasWidthArg, inlineCallback);
    }

    result.htmlBody = out.str();
    return result;
}

} // namespace wikib::latex
