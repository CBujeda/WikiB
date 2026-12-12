#include "wikib/generator/SiteGenerator.hpp"

#include "wikib/core/Logger.hpp"
#include "wikib/core/PathUtils.hpp"
#include "wikib/generator/AssetCopier.hpp"
#include "wikib/navigation/SequenceBuilder.hpp"
#include "wikib/render/PageRenderer.hpp"
#include "wikib/render/TemplateEngine.hpp"
#include "wikib/scanner/ContentScanner.hpp"

#include <sstream>

namespace wikib::generator {

namespace {

const char* kDefaultBaseTemplate = R"(<!DOCTYPE html>
<html lang="{{lang}}">
<head>
  <meta charset="UTF-8">
  <meta name="viewport" content="width=device-width, initial-scale=1.0">
  <title>{{title}}</title>
  <link rel="stylesheet" href="https://cdn.jsdelivr.net/npm/katex@0.16.9/dist/katex.min.css" crossorigin="anonymous">
  <script defer src="https://cdn.jsdelivr.net/npm/katex@0.16.9/dist/katex.min.js" crossorigin="anonymous"></script>
  <script defer src="https://cdn.jsdelivr.net/npm/katex@0.16.9/dist/contrib/auto-render.min.js" crossorigin="anonymous"
    onload="renderMathInElement(document.body, {delimiters: [{left: '$$', right: '$$', display: true}, {left: '$', right: '$', display: false}]});"></script>
  <link rel="stylesheet" href="/assets/css/style.css">
</head>
<body>
  <header>
    <nav aria-label="Hilos de Ariadna">
      {{breadcrumbs}}
    </nav>
  </header>
  <aside{{sidebar_class_attr}}>
    <h2><a href="{{directory_url}}">Directorio</a></h2>
    <nav aria-label="Archivos del directorio">
      <ul>
{{sidebar_items}}
      </ul>
    </nav>
  </aside>
  <main>
    <h1>{{title}}</h1>
{{content}}
{{sequence_footer}}
  </main>
  <script src="/assets/js/course.js" defer></script>
</body>
</html>
)";

const char* kDefaultIndexTemplate = R"({{intro}}
<ul{{list_class_attr}}>
{{items}}</ul>
)";

} // namespace

SiteGenerator::SiteGenerator(core::Config config)
    : m_config(std::move(config)) {}

std::string SiteGenerator::loadTemplateOrDefault(const std::filesystem::path& path,
                                                 const std::string& fallback) const {
    std::error_code ec;
    if (std::filesystem::exists(path, ec) && std::filesystem::is_regular_file(path, ec)) {
        std::string content = core::PathUtils::readFile(path);
        if (!content.empty()) {
            return content;
        }
    }
    core::Logger::warn("Plantilla no encontrada (" + path.string() + "), usando plantilla integrada.");
    return fallback;
}

BuildStats SiteGenerator::build() const {
    BuildStats stats;
    std::error_code ec;

    if (!std::filesystem::exists(m_config.viewsDir, ec)) {
        std::filesystem::create_directories(m_config.viewsDir, ec);
        if (ec) {
            core::Logger::error("No se pudo crear la carpeta de vistas: " + m_config.viewsDir.string());
            return stats;
        }
        core::Logger::info("Carpeta de vistas creada automáticamente: " + m_config.viewsDir.string());
    }

    if (m_config.cleanOutputBeforeBuild && std::filesystem::exists(m_config.outputDir, ec)) {
        core::Logger::info("Limpiando directorio de salida: " + m_config.outputDir.string());
        std::filesystem::remove_all(m_config.outputDir, ec);
    }
    if (!std::filesystem::exists(m_config.outputDir, ec)) {
        std::filesystem::create_directories(m_config.outputDir, ec);
        if (ec) {
            core::Logger::error("No se pudo crear la carpeta de salida: " + m_config.outputDir.string());
            return stats;
        }
        core::Logger::info("Carpeta de salida creada automáticamente: " + m_config.outputDir.string());
    }

    // 1. Scan views/ and construct SiteTree
    core::Logger::info("Escaneando contenido en: " + m_config.viewsDir.string());
    model::SiteTree tree = scanner::ContentScanner::scan(m_config);

    // 2. Parse documents and optional custom directory intro files (_index.*)
    tree.forEachNode([&](model::Node& node) {
        if (node.isDocument()) {
            const auto* parser = m_registry.getParser(node.format);
            if (!parser) {
                core::Logger::warn("Sin parser registrado para: " + node.sourcePath.string());
                return;
            }
            auto parsed = parser->parse(node.sourcePath, node.outputRelativePath, m_config);
            node.metadata = std::move(parsed.metadata);
            node.htmlBody = std::move(parsed.htmlBody);
            node.companionFiles = std::move(parsed.companionFiles);
            node.extraPages = std::move(parsed.extraPages);
            if (!node.metadata.title.empty()) {
                node.displayTitle = node.metadata.title;
            }
        } else if (node.isDirectory() && !node.indexIntroSourcePath.empty()) {
            const auto* parser = m_registry.getParser(node.indexIntroFormat);
            if (parser) {
                auto parsed = parser->parse(node.indexIntroSourcePath, node.outputRelativePath, m_config);
                node.metadata = std::move(parsed.metadata);
                node.htmlBody = std::move(parsed.htmlBody);
                if (!node.metadata.title.empty()) {
                    node.displayTitle = node.metadata.title;
                }
            }
        }
    });

    // Re-sort in case frontmatter specified explicit `order:` values
    tree.sortRecursive();

    // 2.5 Optional custom home page override
    bool standaloneCustomHome = false;
    std::string standaloneCustomHomeHtml;
    if (m_config.customHomeEnabled) {
        if (!std::filesystem::exists(m_config.customHomeFile, ec) ||
            !std::filesystem::is_regular_file(m_config.customHomeFile, ec)) {
            core::Logger::warn("Página de inicio personalizada activada pero no encontrada: " +
                               m_config.customHomeFile.string() + ". Usando índice por defecto.");
        } else {
            const std::string ext = core::PathUtils::toLower(m_config.customHomeFile.extension().string());
            const std::string rawHome = core::PathUtils::readFile(m_config.customHomeFile);
            const std::string trimmedLower = core::PathUtils::toLower(core::PathUtils::trim(rawHome));

            if ((ext == ".html" || ext == ".htm") &&
                (trimmedLower.starts_with("<!doctype") || trimmedLower.starts_with("<html"))) {
                // Full standalone HTML landing page; still supports optional {{children_list}}
                std::ostringstream listHtml;
                listHtml << "<ul class=\"mainPageFormatLink\">\n";
                for (const auto& child : tree.root()->children) {
                    listHtml << "  <li><a href=\"" << child->url << "\"><span>"
                             << core::PathUtils::escapeHtml(child->displayTitle) << "</span></a></li>\n";
                }
                listHtml << "</ul>\n";

                standaloneCustomHomeHtml = render::TemplateEngine::render(
                    rawHome,
                    {{"children_list", listHtml.str()},
                     {"site_title", core::PathUtils::escapeHtml(m_config.siteTitle)}});
                standaloneCustomHome = true;
                core::Logger::info("Usando página de inicio personalizada completa: " + m_config.customHomeFile.string());
            } else {
                model::DocumentFormat fmt = model::DocumentFormat::Html;
                if (ext == ".md" || ext == ".markdown") fmt = model::DocumentFormat::Markdown;
                else if (ext == ".txt") fmt = model::DocumentFormat::PlainText;

                if (const auto* parser = m_registry.getParser(fmt)) {
                    auto parsed = parser->parse(m_config.customHomeFile, "index.html", m_config);
                    tree.root()->metadata = std::move(parsed.metadata);
                    tree.root()->htmlBody = std::move(parsed.htmlBody);
                    if (!tree.root()->metadata.title.empty()) {
                        tree.root()->displayTitle = tree.root()->metadata.title;
                    }
                    core::Logger::info("Usando página de inicio personalizada: " + m_config.customHomeFile.string());
                }
            }
        }
    }

    // 3. Build navigation helpers
    const navigation::SequenceBuilder sequence(tree);

    // 4. Load templates and render every node to disk
    const std::string baseTemplate =
        loadTemplateOrDefault(m_config.templatesDir / "base.html", kDefaultBaseTemplate);
    const std::string indexTemplate =
        loadTemplateOrDefault(m_config.templatesDir / "directory_index.html", kDefaultIndexTemplate);

    const render::PageRenderer renderer(m_config, baseTemplate, indexTemplate);

    tree.forEachNode([&](const model::Node& node) {
        const std::string html =
            (node.isRoot() && standaloneCustomHome)
                ? standaloneCustomHomeHtml
                : renderer.renderPage(node, sequence);
        const auto destPath = m_config.outputDir / node.outputRelativePath;
        if (!core::PathUtils::writeFile(destPath, html)) {
            core::Logger::error("Error al escribir: " + destPath.string());
            return;
        }
        core::Logger::debug("Generado: " + destPath.string());
        if (node.isDirectory()) {
            ++stats.directoriesGenerated;
        } else {
            ++stats.documentsGenerated;
        }

        for (const auto& extraPage : node.extraPages) {
            const std::string extraHtml = renderer.renderExtraPage(node, extraPage);
            const auto extraDest = m_config.outputDir / extraPage.outputRelativePath;
            if (!core::PathUtils::writeFile(extraDest, extraHtml)) {
                core::Logger::error("Error al escribir página auxiliar: " + extraDest.string());
                continue;
            }
            core::Logger::debug("Generado (auxiliar): " + extraDest.string());
        }
    });

    // 5. Copy global and local static assets
    stats.assetsCopied = AssetCopier::copyAll(m_config, tree);
    stats.success = true;

    core::Logger::info("Generación completada -> " + m_config.outputDir.string() +
                       " (" + std::to_string(stats.documentsGenerated) + " páginas, " +
                       std::to_string(stats.directoriesGenerated) + " índices de carpeta, " +
                       std::to_string(stats.assetsCopied) + " assets)");

    return stats;
}

} // namespace wikib::generator
