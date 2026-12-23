/**
 * @file SystemLatexCompiler.cpp
 * @brief Implementación de la compilación de documentos LaTeX con motores del sistema.
 */

#include "wikib/latex/SystemLatexCompiler.hpp"

#include "wikib/core/Logger.hpp"
#include "wikib/core/PathUtils.hpp"
#include "wikib/latex/LatexTextUtils.hpp"

#include <cstdlib>
#include <sstream>

#if defined(__unix__) || defined(__APPLE__)
#include <unistd.h>
#endif

namespace wikib::latex {

namespace {

/// Escapa un argumento para su uso seguro dentro de comillas simples en shell POSIX.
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

/// Elige el motor PDF respetando primero `preferredCommand` y luego el motor requerido por el `.tex`.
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

/// Construye el HTML del visor incrustado de PDF con barra de herramientas.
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

/// Compila el `.tex` a PDF en una carpeta temporal y lo copia junto al HTML de salida.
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

    const int passes = LatexTextUtils::needsMultiplePasses(texContent) ? 2 : 1;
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

/// Copia imágenes/SVG generados por TeX4ht al directorio de salida sin enlazar su CSS global.
void copyAuxMediaAssets(const std::filesystem::path& tempBuildDir,
                        const std::filesystem::path& relativeOutputPath,
                        const core::Config& config) {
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

/// Compila el PDF acompañante (si hay motor disponible) y construye la página HTML final con su barra.
parser::ParsedContent finalizeHtmlWithCompanionPdf(parser::ParsedContent result,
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

/// Extrae el contenido interno de `<body>...</body>` de forma iterativa y segura ante HTML grandes.
std::string extractBodySafely(std::string html) {
    if (auto bodyOpt = core::PathUtils::extractHtmlTagContent(html, "body")) {
        return std::move(*bodyOpt);
    }
    return html;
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

    // Priorizar compiladores TeX->HTML y luego motores PDF estándar
    for (const char* engine : {"make4ht", "htlatex", "pdflatex", "lualatex", "xelatex"}) {
        if (isCommandAvailable(engine)) {
            return std::string(engine);
        }
    }
    return std::nullopt;
}

std::optional<std::string> SystemLatexCompiler::detectRequiredTexEngineFromSource(const std::string& texContent) {
    return LatexTextUtils::detectRequiredEngine(texContent);
}

std::optional<parser::ParsedContent> SystemLatexCompiler::compile(const std::filesystem::path& rootTexPath,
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
    const auto docEngine = LatexTextUtils::detectRequiredEngine(texContent);

    parser::ParsedContent result;
    result.metadata.title = LatexTextUtils::extractTitle(texContent);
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

        std::string html = extractBodySafely(core::PathUtils::readFile(generatedHtml));
        copyAuxMediaAssets(tempBuildDir, relativeOutputPath, config);
        return finalizeHtmlWithCompanionPdf(std::move(result), std::move(html), absTexPath, relativeOutputPath,
                                             config, texContent, docEngine, stem, displayTitle, safeTitle);
    }

    if (engine == "htlatex") {
        // htlatex no soporta documentos LuaTeX/XeTeX; recurrir a solo-PDF con el motor adecuado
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

        std::string html = extractBodySafely(core::PathUtils::readFile(generatedHtml));
        copyAuxMediaAssets(tempBuildDir, relativeOutputPath, config);
        return finalizeHtmlWithCompanionPdf(std::move(result), std::move(html), absTexPath, relativeOutputPath,
                                             config, texContent, docEngine, stem, displayTitle, safeTitle);
    }

    // Modo solo-PDF (pdflatex / lualatex / xelatex)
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

} // namespace wikib::latex
