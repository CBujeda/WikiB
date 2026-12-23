#include "wikib/parser/SystemLatexCompiler.hpp"

#include "wikib/core/Logger.hpp"
#include "wikib/core/PathUtils.hpp"

#include <cctype>
#include <cstdlib>
#include <regex>
#include <sstream>
#include <string_view>
#include <vector>

#if defined(__unix__) || defined(__APPLE__)
#include <unistd.h>
#endif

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

std::string stripLatexComments(std::string_view src) {
    std::string out;
    out.reserve(src.size());
    std::size_t pos = 0;
    while (pos < src.size()) {
        std::size_t lineEnd = src.find('\n', pos);
        const bool hasNewline = (lineEnd != std::string_view::npos);
        const std::size_t end = hasNewline ? lineEnd : src.size();
        const std::string_view line = src.substr(pos, end - pos);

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

std::string shellQuote(const std::string& arg) {
    std::string out = "'";
    for (char c : arg) {
        if (c == '\'') {
            out += "'\\''";
        } else {
            out.push_back(c);
        }
    }
    out.push_back('\'');
    return out;
}

std::string cleanLatexTitleText(std::string_view raw) {
    std::string out;
    out.reserve(raw.size());
    std::size_t i = 0;
    const std::size_t n = raw.size();

    while (i < n) {
        if (raw[i] == '\\') {
            if (i + 1 < n && raw[i + 1] == '\\') {
                // LaTeX line break \\ (with optional * and [...])
                i += 2;
                if (i < n && raw[i] == '*') {
                    ++i;
                }
                while (i < n && std::isspace(static_cast<unsigned char>(raw[i]))) {
                    ++i;
                }
                if (i < n && raw[i] == '[') {
                    const std::size_t closeBracket = raw.find(']', i + 1);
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
                        std::size_t argPos = cmdEnd;
                        while (argPos < n && std::isspace(static_cast<unsigned char>(raw[argPos]))) {
                            ++argPos;
                        }
                        if (argPos < n && raw[argPos] == '{') {
                            const std::size_t closeBrace = findMatchingBrace(raw, argPos);
                            if (closeBrace != std::string_view::npos) {
                                out += cleanLatexTitleText(raw.substr(argPos + 1, closeBrace - argPos - 1));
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

    // Collapse consecutive whitespace to a single space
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

std::string extractTexTitle(const std::string& texContent) {
    const std::string clean = stripLatexComments(texContent);
    const std::string_view sv(clean);
    const std::string_view needle = "\\title";

    std::size_t pos = 0;
    while ((pos = sv.find(needle, pos)) != std::string_view::npos) {
        const std::size_t after = pos + needle.size();
        if (after < sv.size() && std::isalpha(static_cast<unsigned char>(sv[after]))) {
            pos = after;
            continue;
        }
        std::size_t bracePos = after;
        while (bracePos < sv.size() && std::isspace(static_cast<unsigned char>(sv[bracePos]))) {
            ++bracePos;
        }
        if (bracePos < sv.size() && sv[bracePos] == '{') {
            const std::size_t closeBrace = findMatchingBrace(sv, bracePos);
            if (closeBrace != std::string_view::npos) {
                return cleanLatexTitleText(sv.substr(bracePos + 1, closeBrace - bracePos - 1));
            }
        }
        pos = after;
    }
    return {};
}

bool needsMultiplePasses(const std::string& texContent) {
    return texContent.find("\\tableofcontents") != std::string::npos ||
           texContent.find("\\ref{") != std::string::npos ||
           texContent.find("\\cite{") != std::string::npos ||
           texContent.find("\\makeindex") != std::string::npos;
}

std::optional<std::string> detectPdfEngine(const std::string& preferredCommand,
                                           const std::optional<std::string>& docEngine) {
    const std::string pref = core::PathUtils::toLower(core::PathUtils::trim(preferredCommand));
    if (pref == "pdflatex" || pref == "lualatex" || pref == "xelatex") {
        if (SystemLatexCompiler::isCommandAvailable(pref)) {
            return pref;
        }
    }

    if (docEngine.has_value()) {
        if (*docEngine == "lualatex" || *docEngine == "xelatex" || *docEngine == "pdflatex") {
            if (SystemLatexCompiler::isCommandAvailable(*docEngine)) {
                return *docEngine;
            }
        } else if (*docEngine == "unicode") {
            for (const char* engine : {"lualatex", "xelatex"}) {
                if (SystemLatexCompiler::isCommandAvailable(engine)) {
                    return std::string(engine);
                }
            }
        }
    }

    for (const char* engine : {"pdflatex", "lualatex", "xelatex"}) {
        if (SystemLatexCompiler::isCommandAvailable(engine)) {
            return std::string(engine);
        }
    }
    return std::nullopt;
}

std::string buildPdfViewerHtml(const std::string& pdfWebUrl,
                               const std::string& safeTitle,
                               const std::string& backHtmlUrl) {
    std::ostringstream html;
    html << "<div class=\"latex-pdf-toolbar\">\n";
    if (!backHtmlUrl.empty()) {
        html << "  <a class=\"latex-btn\" href=\"" << backHtmlUrl << "\">&larr; Volver a versión HTML</a>\n";
    }
    html << "  <a class=\"latex-btn\" href=\"" << pdfWebUrl << "\" target=\"_blank\" rel=\"noopener\">Abrir PDF en nueva pestaña</a>\n"
         << "  <a class=\"latex-btn\" href=\"" << pdfWebUrl << "\" download>Descargar PDF</a>\n"
         << "</div>\n"
         << "<div class=\"latex-pdf-viewer\">\n"
         << "  <iframe src=\"" << pdfWebUrl << "\" title=\"" << safeTitle
         << "\" width=\"100%\" height=\"820\" style=\"border: 2px solid var(--fg); background: #fff;\"></iframe>\n"
         << "</div>\n";
    return html.str();
}

std::optional<std::string> compilePdfArtifact(const std::filesystem::path& absTexPath,
                                              const std::filesystem::path& relativeOutputPath,
                                              const core::Config& config,
                                              const std::string& pdfEngine,
                                              const std::string& texContent) {
    std::error_code ec;
    const auto texDir = absTexPath.parent_path();
    const std::string texFilename = absTexPath.filename().string();
    const std::string stem = absTexPath.stem().string();

    const auto tempPdfDir = std::filesystem::temp_directory_path(ec) / ("wikib_pdf_" + stem);
    std::filesystem::remove_all(tempPdfDir, ec);
    std::filesystem::create_directories(tempPdfDir, ec);

    struct Cleanup {
        std::filesystem::path dir;
        ~Cleanup() {
            std::error_code ignoreEc;
            std::filesystem::remove_all(dir, ignoreEc);
        }
    } cleanup{tempPdfDir};

    const int passes = needsMultiplePasses(texContent) ? 2 : 1;
    const std::string cmd =
        "cd " + shellQuote(texDir.string()) + " && " +
        pdfEngine + " -interaction=nonstopmode -halt-on-error -output-directory=" +
        shellQuote(tempPdfDir.string()) + " " + shellQuote(texFilename) + " >/dev/null 2>&1";

    core::Logger::info("Compilando PDF LaTeX con " + pdfEngine + " (" + std::to_string(passes) +
                       (passes > 1 ? " pasadas): " : " pasada): ") + absTexPath.filename().string());

    for (int pass = 0; pass < passes; ++pass) {
        if (std::system(cmd.c_str()) != 0) {
            core::Logger::warn("Fallo compilando PDF con " + pdfEngine + ": " + absTexPath.string());
            return std::nullopt;
        }
    }

    const auto generatedPdf = tempPdfDir / (stem + ".pdf");
    if (!std::filesystem::exists(generatedPdf, ec)) {
        core::Logger::warn("El motor " + pdfEngine + " no generó el PDF esperado: " + generatedPdf.string());
        return std::nullopt;
    }

    std::filesystem::path pdfRelPath = relativeOutputPath;
    pdfRelPath.replace_extension(".pdf");
    const auto pdfDestPath = config.outputDir / pdfRelPath;
    if (pdfDestPath.has_parent_path()) {
        std::filesystem::create_directories(pdfDestPath.parent_path(), ec);
    }
    std::filesystem::copy_file(generatedPdf, pdfDestPath,
                               std::filesystem::copy_options::overwrite_existing, ec);
    if (ec) {
        core::Logger::warn("No se pudo copiar el PDF generado a " + pdfDestPath.string());
        return std::nullopt;
    }

    return core::PathUtils::toWebUrl(pdfRelPath, false);
}

void copyAuxMediaAssets(const std::filesystem::path& tempBuildDir,
                        const std::filesystem::path& relativeOutputPath,
                        const core::Config& config) {
    // Copy auxiliary media assets generated by TeX4ht (images, svg) into output dir.
    // We intentionally do NOT link the generated .css because it overrides global `body` rules
    // (e.g. `max-width: 80ch`, `background-color: Canvas`); instead, `.latex-html-content` is styled in style.css.
    std::error_code ec;
    const auto outputParent = config.outputDir / relativeOutputPath.parent_path();
    std::filesystem::create_directories(outputParent, ec);
    for (const auto& entry : std::filesystem::directory_iterator(tempBuildDir, ec)) {
        if (!entry.is_regular_file()) continue;
        const std::string ext = core::PathUtils::toLower(entry.path().extension().string());
        if (ext == ".png" || ext == ".svg" || ext == ".jpg" || ext == ".jpeg") {
            std::filesystem::copy_file(entry.path(), outputParent / entry.path().filename(),
                                       std::filesystem::copy_options::overwrite_existing, ec);
        }
    }
}

ParsedContent finalizeHtmlWithCompanionPdf(ParsedContent result,
                                           std::string html,
                                           const std::filesystem::path& absTexPath,
                                           const std::filesystem::path& relativeOutputPath,
                                           const core::Config& config,
                                           const std::string& texContent,
                                           const std::optional<std::string>& docEngine,
                                           const std::string& stem,
                                           const std::string& displayTitle,
                                           const std::string& safeTitle) {
    std::string headerToolbar;
    if (const auto pdfEngineOpt = detectPdfEngine(config.latexCommand, docEngine)) {
        if (const auto pdfWebUrlOpt = compilePdfArtifact(absTexPath, relativeOutputPath, config, *pdfEngineOpt, texContent)) {
            const std::string& pdfWebUrl = *pdfWebUrlOpt;
            std::filesystem::path pdfPageRelPath = relativeOutputPath;
            pdfPageRelPath.replace_filename(stem + "-pdf.html");

            const std::string pdfPageWebUrl = core::PathUtils::toWebUrl(pdfPageRelPath, false);
            const std::string htmlPageWebUrl = core::PathUtils::toWebUrl(relativeOutputPath, false);

            headerToolbar =
                "<div class=\"latex-pdf-toolbar\">\n"
                "  <a class=\"latex-btn\" href=\"" + pdfPageWebUrl + "\">Ver versión PDF</a>\n"
                "  <a class=\"latex-btn\" href=\"" + pdfWebUrl + "\" download>Descargar PDF</a>\n"
                "</div>\n";

            model::ExtraPage pdfViewerPage;
            pdfViewerPage.title = displayTitle + " (PDF)";
            pdfViewerPage.outputRelativePath = pdfPageRelPath;
            pdfViewerPage.htmlBody = buildPdfViewerHtml(pdfWebUrl, safeTitle, htmlPageWebUrl);
            result.extraPages.push_back(std::move(pdfViewerPage));
        }
    }

    std::ostringstream finalHtml;
    finalHtml << headerToolbar;
    finalHtml << "<div class=\"latex-html-content\">\n" << html << "\n</div>\n";
    result.htmlBody = finalHtml.str();
    return result;
}

} // namespace

bool SystemLatexCompiler::isCommandAvailable(const std::string& command) {
    if (command.empty()) {
        return false;
    }

    const char* pathEnv = std::getenv("PATH");
    if (!pathEnv) {
        return false;
    }

    std::istringstream ss(pathEnv);
    std::string dir;
    while (std::getline(ss, dir, ':')) {
        if (dir.empty()) {
            continue;
        }
        const std::filesystem::path candidate = std::filesystem::path(dir) / command;
        std::error_code ec;
        if (std::filesystem::exists(candidate, ec) && std::filesystem::is_regular_file(candidate, ec)) {
#if defined(__unix__) || defined(__APPLE__)
            if (::access(candidate.c_str(), X_OK) == 0) {
                return true;
            }
#else
            return true;
#endif
        }
    }
    return false;
}

std::optional<std::string> SystemLatexCompiler::detectEngine(const std::string& preferredCommand) {
    const std::string pref = core::PathUtils::toLower(core::PathUtils::trim(preferredCommand));
    if (!pref.empty() && pref != "auto") {
        if (isCommandAvailable(pref)) {
            return pref;
        }
        return std::nullopt;
    }

    // Prefer TeX->HTML compilers first if available, otherwise standard PDF LaTeX engines
    for (const char* engine : {"make4ht", "htlatex", "pdflatex", "lualatex", "xelatex"}) {
        if (isCommandAvailable(engine)) {
            return std::string(engine);
        }
    }
    return std::nullopt;
}

std::optional<std::string> SystemLatexCompiler::detectRequiredTexEngineFromSource(const std::string& texContent) {
    // 1. Inspect the first 20 lines (with comments intact) for magic % !TEX program directives
    static const std::regex magicRe(R"(^\s*%\s*!TEX\s+(?:TS-)?program\s*=\s*(lualatex|xelatex|pdflatex)\b)",
                                    std::regex::icase);
    std::istringstream in(texContent);
    std::string line;
    for (int lineNo = 0; lineNo < 20 && std::getline(in, line); ++lineNo) {
        std::smatch m;
        if (std::regex_search(line, m, magicRe)) {
            return core::PathUtils::toLower(m[1].str());
        }
    }

    // 2. Inspect uncommented source for engine-specific packages/primitives
    const std::string clean = stripLatexComments(texContent);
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

std::optional<ParsedContent> SystemLatexCompiler::compile(const std::filesystem::path& rootTexPath,
                                                          const std::filesystem::path& relativeOutputPath,
                                                          const core::Config& config) {
    const auto engineOpt = detectEngine(config.latexCommand);
    if (!engineOpt.has_value()) {
        return std::nullopt;
    }

    const std::string& engine = *engineOpt;
    std::error_code ec;
    const auto absTexPath = std::filesystem::weakly_canonical(rootTexPath, ec);
    const auto texDir = absTexPath.parent_path();
    const std::string texFilename = absTexPath.filename().string();
    const std::string stem = absTexPath.stem().string();
    const std::string texContent = core::PathUtils::readFile(absTexPath);
    const auto docEngine = detectRequiredTexEngineFromSource(texContent);

    ParsedContent result;
    result.metadata.title = extractTexTitle(texContent);
    const std::string displayTitle =
        result.metadata.title.empty() ? core::PathUtils::cleanDisplayName(stem) : result.metadata.title;
    const std::string safeTitle = core::PathUtils::escapeHtml(displayTitle);

    if (engine == "make4ht") {
        const auto tempBuildDir = std::filesystem::temp_directory_path(ec) / ("wikib_html_" + stem);
        std::filesystem::remove_all(tempBuildDir, ec);
        std::filesystem::create_directories(tempBuildDir, ec);

        struct Cleanup {
            std::filesystem::path buildDir;
            ~Cleanup() {
                std::error_code ignoreEc;
                std::filesystem::remove_all(buildDir, ignoreEc);
            }
        } cleanup{tempBuildDir};

        std::string engineFlag;
        if (docEngine.has_value()) {
            if (*docEngine == "lualatex" && isCommandAvailable("lualatex")) {
                engineFlag = "-l ";
            } else if (*docEngine == "xelatex" && isCommandAvailable("xelatex")) {
                engineFlag = "-x ";
            } else if (*docEngine == "unicode") {
                if (isCommandAvailable("lualatex")) {
                    engineFlag = "-l ";
                } else if (isCommandAvailable("xelatex")) {
                    engineFlag = "-x ";
                }
            }
        }

        const std::string cmd =
            "cd " + shellQuote(texDir.string()) + " && " +
            "make4ht " + engineFlag + "-f html5 -B " + shellQuote(tempBuildDir.string()) +
            " " + shellQuote(texFilename) + " >/dev/null 2>&1";

        core::Logger::info("Compilando LaTeX (HTML) con " + engine +
                           (engineFlag.empty() ? "" : (" " + core::PathUtils::trim(engineFlag))) +
                           ": " + rootTexPath.string());
        if (std::system(cmd.c_str()) != 0) {
            core::Logger::warn("Fallo compilando HTML con " + engine + ": " + rootTexPath.string());
            return std::nullopt;
        }

        const auto generatedHtml = tempBuildDir / (stem + ".html");
        if (!std::filesystem::exists(generatedHtml, ec)) {
            core::Logger::warn("No se encontró el HTML generado por " + engine + ": " + generatedHtml.string());
            return std::nullopt;
        }

        std::string html = core::PathUtils::readFile(generatedHtml);
        static const std::regex bodyRe(R"(<body[^>]*>([\s\S]*?)</body>)", std::regex::icase);
        std::smatch m;
        if (std::regex_search(html, m, bodyRe)) {
            html = m[1].str();
        }

        copyAuxMediaAssets(tempBuildDir, relativeOutputPath, config);
        return finalizeHtmlWithCompanionPdf(std::move(result), std::move(html), absTexPath, relativeOutputPath,
                                             config, texContent, docEngine, stem, displayTitle, safeTitle);
    }

    if (engine == "htlatex") {
        // htlatex cannot run LuaTeX/XeTeX documents; fall back to PDF-only mode with the appropriate engine
        if (docEngine.has_value() &&
            (*docEngine == "lualatex" || *docEngine == "xelatex" || *docEngine == "unicode")) {
            if (const auto pdfEngineOpt = detectPdfEngine(config.latexCommand, docEngine)) {
                if (const auto pdfWebUrlOpt = compilePdfArtifact(absTexPath, relativeOutputPath, config,
                                                                 *pdfEngineOpt, texContent)) {
                    result.htmlBody = buildPdfViewerHtml(*pdfWebUrlOpt, safeTitle, "");
                    return result;
                }
            }
            return std::nullopt;
        }

        const auto tempBuildDir = std::filesystem::temp_directory_path(ec) / ("wikib_html_" + stem);
        std::filesystem::remove_all(tempBuildDir, ec);
        std::filesystem::create_directories(tempBuildDir, ec);

        struct Cleanup {
            std::filesystem::path buildDir;
            ~Cleanup() {
                std::error_code ignoreEc;
                std::filesystem::remove_all(buildDir, ignoreEc);
            }
        } cleanup{tempBuildDir};

        const std::string outDirFlag = "-d" + tempBuildDir.string() + "/";
        const std::string cmd =
            "cd " + shellQuote(texDir.string()) + " && " +
            "htlatex " + shellQuote(texFilename) + " 'html,5' '' " + shellQuote(outDirFlag) +
            " >/dev/null 2>&1";

        core::Logger::info("Compilando LaTeX (HTML) con htlatex: " + rootTexPath.string());
        if (std::system(cmd.c_str()) != 0) {
            core::Logger::warn("Fallo compilando HTML con htlatex: " + rootTexPath.string());
            return std::nullopt;
        }

        const auto generatedHtml = tempBuildDir / (stem + ".html");
        if (!std::filesystem::exists(generatedHtml, ec)) {
            core::Logger::warn("No se encontró el HTML generado por htlatex: " + generatedHtml.string());
            return std::nullopt;
        }

        std::string html = core::PathUtils::readFile(generatedHtml);
        static const std::regex bodyRe(R"(<body[^>]*>([\s\S]*?)</body>)", std::regex::icase);
        std::smatch m;
        if (std::regex_search(html, m, bodyRe)) {
            html = m[1].str();
        }

        copyAuxMediaAssets(tempBuildDir, relativeOutputPath, config);
        return finalizeHtmlWithCompanionPdf(std::move(result), std::move(html), absTexPath, relativeOutputPath,
                                             config, texContent, docEngine, stem, displayTitle, safeTitle);
    }

    // PDF-only mode (pdflatex / lualatex / xelatex)
    const std::string pref = core::PathUtils::toLower(core::PathUtils::trim(config.latexCommand));
    std::string effectiveEngine = engine;
    if (pref.empty() || pref == "auto") {
        if (const auto resolved = detectPdfEngine(config.latexCommand, docEngine)) {
            effectiveEngine = *resolved;
        }
    }

    const auto pdfWebUrlOpt = compilePdfArtifact(absTexPath, relativeOutputPath, config, effectiveEngine, texContent);
    if (!pdfWebUrlOpt.has_value()) {
        return std::nullopt;
    }

    result.htmlBody = buildPdfViewerHtml(*pdfWebUrlOpt, safeTitle, "");
    return result;
}

} // namespace wikib::parser
