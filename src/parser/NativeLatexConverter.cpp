#include "wikib/parser/NativeLatexConverter.hpp"

#include "wikib/core/PathUtils.hpp"
#include "wikib/parser/LatexIncludeResolver.hpp"

#include <regex>
#include <sstream>
#include <vector>

namespace wikib::parser {

namespace {

std::string stripComments(const std::string& src) {
    std::istringstream in(src);
    std::ostringstream out;
    std::string line;
    while (std::getline(in, line)) {
        for (std::size_t i = 0; i < line.size(); ++i) {
            if (line[i] == '%' && (i == 0 || line[i - 1] != '\\')) {
                line.erase(i);
                break;
            }
        }
        out << line << '\n';
    }
    return out.str();
}

std::string convertInlineLatex(std::string text) {
    // Protect math blocks $...$ and $$...$$ by splitting around them
    std::string result;
    std::size_t i = 0;
    const std::size_t n = text.size();

    auto transformNonMath = [](std::string chunk) {
        chunk = core::PathUtils::escapeHtml(chunk);
        chunk = std::regex_replace(chunk, std::regex(R"(\\textbf\{([^}]*)\})"), "<strong>$1</strong>");
        chunk = std::regex_replace(chunk, std::regex(R"(\\(?:textit|emph)\{([^}]*)\})"), "<em>$1</em>");
        chunk = std::regex_replace(chunk, std::regex(R"(\\texttt\{([^}]*)\})"), "<code>$1</code>");
        chunk = std::regex_replace(chunk, std::regex(R"(\\underline\{([^}]*)\})"), "<u>$1</u>");
        chunk = std::regex_replace(chunk, std::regex(R"(\\href\{([^}]*)\}\{([^}]*)\})"), "<a href=\"$1\">$2</a>");
        chunk = std::regex_replace(chunk, std::regex(R"(\\url\{([^}]*)\})"), "<a href=\"$1\">$1</a>");
        chunk = std::regex_replace(chunk, std::regex(R"(\\includegraphics(?:\[[^\]]*\])?\{([^}]*)\})"),
                                   "<figure><img src=\"$1\" alt=\"$1\"></figure>");
        chunk = std::regex_replace(chunk, std::regex(R"(\\\\)"), "<br>");
        chunk = std::regex_replace(chunk, std::regex(R"(\\% )"), "% ");
        chunk = std::regex_replace(chunk, std::regex(R"(\\_)"), "_");
        chunk = std::regex_replace(chunk, std::regex(R"(\\&)"), "&amp;");
        chunk = std::regex_replace(chunk, std::regex(R"(\\#)"), "#");
        chunk = std::regex_replace(chunk, std::regex(R"(\\(?:label|ref|cite)\{[^}]*\})"), "");
        return chunk;
    };

    std::string buffer;
    while (i < n) {
        if (text[i] == '$' && (i == 0 || text[i - 1] != '\\')) {
            result += transformNonMath(buffer);
            buffer.clear();

            if (i + 1 < n && text[i + 1] == '$') {
                const std::size_t close = text.find("$$", i + 2);
                if (close != std::string::npos) {
                    result += text.substr(i, close - i + 2);
                    i = close + 2;
                    continue;
                }
            } else {
                std::size_t close = i + 1;
                while (close < n && !(text[close] == '$' && text[close - 1] != '\\')) {
                    ++close;
                }
                if (close < n) {
                    result += text.substr(i, close - i + 1);
                    i = close + 1;
                    continue;
                }
            }
        }
        buffer.push_back(text[i]);
        ++i;
    }
    if (!buffer.empty()) {
        result += transformNonMath(buffer);
    }
    return result;
}

} // namespace

ParsedContent NativeLatexConverter::convertFile(const std::filesystem::path& rootTexPath) {
    const std::string expanded = LatexIncludeResolver::resolve(rootTexPath);
    return convertSource(expanded);
}

ParsedContent NativeLatexConverter::convertSource(const std::string& latexSource) {
    ParsedContent result;
    const std::string clean = stripComments(latexSource);

    // Extract \title{...}
    static const std::regex titleRe(R"(\\title\s*\{([^}]+)\})");
    std::smatch titleMatch;
    if (std::regex_search(clean, titleMatch, titleRe)) {
        result.metadata.title = core::PathUtils::trim(titleMatch[1].str());
    }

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

    std::istringstream in(body);
    std::ostringstream out;
    std::string line;

    bool inVerbatim = false;
    bool inMathEnv = false;
    bool inList = false;
    std::string listTag;
    std::string paragraph;

    auto flushParagraph = [&]() {
        const std::string trimmed = core::PathUtils::trim(paragraph);
        if (!trimmed.empty()) {
            out << "<p>" << convertInlineLatex(trimmed) << "</p>\n";
        }
        paragraph.clear();
    };

    static const std::regex sectionRe(R"(^\\(chapter|section|subsection|subsubsection)\*?\s*\{([^}]+)\})");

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

        // Lists
        if (trimmed == "\\begin{itemize}" || trimmed == "\\begin{enumerate}") {
            flushParagraph();
            listTag = (trimmed == "\\begin{itemize}") ? "ul" : "ol";
            out << "<" << listTag << ">\n";
            inList = true;
            continue;
        }
        if (trimmed == "\\end{itemize}" || trimmed == "\\end{enumerate}") {
            if (inList) {
                out << "</" << listTag << ">\n";
                inList = false;
            }
            continue;
        }
        if (inList && trimmed.starts_with("\\item")) {
            const std::string itemContent = core::PathUtils::trim(trimmed.substr(5));
            out << "  <li>" << convertInlineLatex(itemContent) << "</li>\n";
            continue;
        }

        // Headings
        std::smatch secMatch;
        if (std::regex_search(trimmed, secMatch, sectionRe)) {
            flushParagraph();
            const std::string kind = secMatch[1].str();
            const std::string text = secMatch[2].str();
            int level = 2;
            if (kind == "chapter") level = 2;
            else if (kind == "section") level = 2;
            else if (kind == "subsection") level = 3;
            else if (kind == "subsubsection") level = 4;
            out << "<h" << level << ">" << convertInlineLatex(text) << "</h" << level << ">\n";
            continue;
        }

        // Skip figure/center wrapper commands while letting \includegraphics / \caption pass
        if (trimmed.starts_with("\\begin{figure") || trimmed.starts_with("\\end{figure") ||
            trimmed == "\\centering" || trimmed == "\\begin{center}" || trimmed == "\\end{center}") {
            continue;
        }
        if (trimmed.starts_with("\\caption{") && trimmed.back() == '}') {
            const std::string cap = trimmed.substr(9, trimmed.size() - 10);
            out << "<figcaption>" << convertInlineLatex(cap) << "</figcaption>\n";
            continue;
        }

        if (!paragraph.empty()) {
            paragraph.push_back(' ');
        }
        paragraph += trimmed;
    }

    flushParagraph();
    result.htmlBody = out.str();
    return result;
}

} // namespace wikib::parser
