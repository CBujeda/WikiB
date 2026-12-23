/**
 * @file LatexTableRenderer.cpp
 * @brief Implementación del renderizado de tablas LaTeX (`tabular`, `tabular*`, `tabularx`) a HTML.
 */

#include "wikib/latex/LatexTableRenderer.hpp"

#include "wikib/core/PathUtils.hpp"
#include "wikib/latex/LatexTextUtils.hpp"

#include <cctype>
#include <charconv>
#include <sstream>
#include <vector>

namespace wikib::latex {

namespace {

/// Elimina reglas horizontales (`\toprule`, `\midrule`, `\bottomrule`, `\hline`, etc.) y detecta separadores de cabecera.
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
                std::size_t pos = LatexTextUtils::skipWhitespace(row, cmdEnd);
                // Especificación opcional (...) de recorte en \cmidrule(lr){...}
                if (cmd == "cmidrule" && pos < n && row[pos] == '(') {
                    const std::size_t closeParen = row.find(')', pos + 1);
                    if (closeParen != std::string_view::npos) {
                        pos = LatexTextUtils::skipWhitespace(row, closeParen + 1);
                    }
                }
                // Especificación opcional [...] de grosor o espaciado
                if (pos < n && row[pos] == '[') {
                    const std::size_t closeBracket = LatexTextUtils::findMatchingBracket(row, pos);
                    if (closeBracket != std::string_view::npos) {
                        pos = LatexTextUtils::skipWhitespace(row, closeBracket + 1);
                    }
                }
                // Rango obligatorio {...} en \cline y \cmidrule
                if ((cmd == "cline" || cmd == "cmidrule") && pos < n && row[pos] == '{') {
                    const std::size_t closeBrace = LatexTextUtils::findMatchingBrace(row, pos);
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

/// Divide el cuerpo de una tabla en filas usando `\\` fuera de llaves `{...}` y modo matemático `$...$`.
std::vector<std::string> splitTabularRows(std::string_view body) {
    std::vector<std::string> rows;
    int braceDepth = 0;
    bool inMath = false;
    std::size_t start = 0;
    std::size_t i = 0;
    const std::size_t n = body.size();

    while (i < n) {
        if (body[i] == '$' && !LatexTextUtils::isEscaped(body, i)) {
            inMath = !inMath;
            ++i;
            continue;
        }
        if (!inMath && !LatexTextUtils::isEscaped(body, i)) {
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
                const std::size_t afterWs = LatexTextUtils::skipWhitespace(body, i);
                if (afterWs < n && body[afterWs] == '[') {
                    const std::size_t closeBracket = LatexTextUtils::findMatchingBracket(body, afterWs);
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

/// Divide una fila en celdas usando `&` fuera de llaves `{...}` y modo matemático `$...$`.
std::vector<std::string> splitTabularCells(std::string_view row) {
    std::vector<std::string> cells;
    int braceDepth = 0;
    bool inMath = false;
    std::size_t start = 0;

    for (std::size_t i = 0; i < row.size(); ++i) {
        if (row[i] == '$' && !LatexTextUtils::isEscaped(row, i)) {
            inMath = !inMath;
            continue;
        }
        if (!inMath && !LatexTextUtils::isEscaped(row, i)) {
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

/// Comprueba si una celda entera está envuelta en `\textbf{...}` para heurística de cabecera.
bool isWrappedInTextbf(std::string_view cell) {
    if (!cell.starts_with("\\textbf")) {
        return false;
    }
    const std::size_t pos = LatexTextUtils::skipWhitespace(cell, 7);
    if (pos >= cell.size() || cell[pos] != '{') {
        return false;
    }
    return LatexTextUtils::findMatchingBrace(cell, pos) == cell.size() - 1;
}

/// Parsea `\multicolumn{N}{align}{contenido}` y devuelve `colspan` y contenido interno.
bool parseMulticolumn(std::string_view cell, int& outColspan, std::string_view& outContent) {
    const std::string_view cmd = "\\multicolumn";
    if (!cell.starts_with(cmd)) {
        return false;
    }
    std::size_t pos = cmd.size();
    if (pos < cell.size() && std::isalpha(static_cast<unsigned char>(cell[pos]))) {
        return false;
    }

    // Argumento 1: número de columnas
    pos = LatexTextUtils::skipWhitespace(cell, pos);
    if (pos >= cell.size() || cell[pos] != '{') {
        return false;
    }
    const std::size_t closeSpan = LatexTextUtils::findMatchingBrace(cell, pos);
    if (closeSpan == std::string_view::npos) {
        return false;
    }
    const std::string spanStr = core::PathUtils::trim(cell.substr(pos + 1, closeSpan - pos - 1));
    int span = 0;
    const auto [ptr, ec] = std::from_chars(spanStr.data(), spanStr.data() + spanStr.size(), span);
    if (ec != std::errc{} || ptr != spanStr.data() + spanStr.size() || span < 1) {
        return false;
    }

    // Argumento 2: alineación (se omite en la salida HTML básica)
    pos = LatexTextUtils::skipWhitespace(cell, closeSpan + 1);
    if (pos >= cell.size() || cell[pos] != '{') {
        return false;
    }
    const std::size_t closeAlign = LatexTextUtils::findMatchingBrace(cell, pos);
    if (closeAlign == std::string_view::npos) {
        return false;
    }

    // Argumento 3: contenido de la celda
    pos = LatexTextUtils::skipWhitespace(cell, closeAlign + 1);
    if (pos >= cell.size() || cell[pos] != '{') {
        return false;
    }
    const std::size_t closeContent = LatexTextUtils::findMatchingBrace(cell, pos);
    if (closeContent == std::string_view::npos) {
        return false;
    }

    // Asegurar que no haya contenido adicional fuera de \multicolumn{...}{...}{...}
    if (LatexTextUtils::skipWhitespace(cell, closeContent + 1) != cell.size()) {
        return false;
    }

    outColspan = span;
    outContent = cell.substr(pos + 1, closeContent - pos - 1);
    return true;
}

void writeCellHtml(std::ostringstream& out,
                   const char* tag,
                   std::string_view cell,
                   const LatexTableRenderer::InlineRenderer& renderInline) {
    int colspan = 1;
    std::string_view content = cell;
    if (parseMulticolumn(cell, colspan, content)) {
        out << '<' << tag << " colspan=\"" << colspan << "\">" << renderInline(content) << "</" << tag << '>';
    } else {
        out << '<' << tag << '>' << renderInline(cell) << "</" << tag << '>';
    }
}

} // namespace

bool LatexTableRenderer::startsWithTabularBegin(std::string_view trimmed,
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

std::string LatexTableRenderer::render(std::string_view rawAfterBegin,
                                       bool hasWidthArg,
                                       const InlineRenderer& renderInline) {
    std::size_t pos = LatexTextUtils::skipWhitespace(rawAfterBegin, 0);

    // tabular* y tabularx reciben un argumento obligatorio {ancho}
    if (hasWidthArg && pos < rawAfterBegin.size() && rawAfterBegin[pos] == '{') {
        const std::size_t closeWidth = LatexTextUtils::findMatchingBrace(rawAfterBegin, pos);
        if (closeWidth != std::string_view::npos) {
            pos = LatexTextUtils::skipWhitespace(rawAfterBegin, closeWidth + 1);
        }
    }

    // Posición vertical opcional [t|c|b]
    if (pos < rawAfterBegin.size() && rawAfterBegin[pos] == '[') {
        const std::size_t closeOpt = LatexTextUtils::findMatchingBracket(rawAfterBegin, pos);
        if (closeOpt != std::string_view::npos) {
            pos = LatexTextUtils::skipWhitespace(rawAfterBegin, closeOpt + 1);
        }
    }

    // Especificación obligatoria de columnas {colspec}
    if (pos < rawAfterBegin.size() && rawAfterBegin[pos] == '{') {
        const std::size_t closeSpec = LatexTextUtils::findMatchingBrace(rawAfterBegin, pos);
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
            writeCellHtml(out, "th", cell, renderInline);
        }
        out << "</tr>\n</thead>\n";
        bodyStart = 1;
    }
    if (bodyStart < rows.size()) {
        out << "<tbody>\n";
        for (std::size_t r = bodyStart; r < rows.size(); ++r) {
            out << "<tr>";
            for (const auto& cell : rows[r]) {
                writeCellHtml(out, "td", cell, renderInline);
            }
            out << "</tr>\n";
        }
        out << "</tbody>\n";
    }
    out << "</table>\n";
    return out.str();
}

} // namespace wikib::latex
