#include "wikib/scanner/ContentScanner.hpp"

#include "wikib/core/Logger.hpp"
#include "wikib/core/PathUtils.hpp"
#include "wikib/latex/LatexDependencyScanner.hpp"

#include <functional>

namespace wikib::scanner {

model::DocumentFormat ContentScanner::detectFormat(const std::filesystem::path& path) {
    const std::string ext = core::PathUtils::toLower(path.extension().string());
    if (ext == ".md" || ext == ".markdown") {
        return model::DocumentFormat::Markdown;
    }
    if (ext == ".html" || ext == ".htm") {
        return model::DocumentFormat::Html;
    }
    if (ext == ".tex") {
        return model::DocumentFormat::Latex;
    }
    if (ext == ".txt") {
        return model::DocumentFormat::PlainText;
    }
    if (ext == ".pdf") {
        return model::DocumentFormat::Pdf;
    }
    return model::DocumentFormat::None;
}

bool ContentScanner::isCustomIndexStem(const std::string& stem) {
    const std::string lower = core::PathUtils::toLower(stem);
    return lower == "_index" || lower == "index";
}

bool ContentScanner::isIgnoredAuxiliaryFile(const std::filesystem::path& path) {
    const std::string filename = path.filename().string();
    if (!filename.empty() && filename[0] == '.') {
        return true;
    }
    const std::string ext = core::PathUtils::toLower(path.extension().string());
    // Ignore LaTeX / TeX4ht build artifacts and legacy 11ty files
    return ext == ".aux" || ext == ".log" || ext == ".toc" || ext == ".out" ||
           ext == ".bbl" || ext == ".blg" || ext == ".idx" || ext == ".ilg" ||
           ext == ".ind" || ext == ".fls" || ext == ".fdb_latexmk" || ext == ".synctex" ||
           ext == ".gz"  || ext == ".sty" || ext == ".cls" || ext == ".bib" ||
           ext == ".4ct" || ext == ".4tc" || ext == ".dvi" || ext == ".idv" ||
           ext == ".lg"  || ext == ".xref" || ext == ".tmp" ||
           ext == ".njk" || ext == ".11tydata";
}

model::SiteTree ContentScanner::scan(const core::Config& config) {
    model::SiteTree tree;
    tree.root()->sourcePath = config.viewsDir;
    tree.root()->displayTitle = config.rootBreadcrumbName;

    std::error_code ec;
    if (!std::filesystem::exists(config.viewsDir, ec)) {
        core::Logger::error("El directorio de vistas no existe: " + config.viewsDir.string());
        return tree;
    }

    const latex::LatexScanResult latexInfo = latex::LatexDependencyScanner::scan(config.viewsDir);

    std::function<void(const std::filesystem::path&, model::Node&)> scanDir =
        [&](const std::filesystem::path& currentDir, model::Node& parentNode) {
            std::error_code iterEc;
            for (const auto& entry : std::filesystem::directory_iterator(currentDir, iterEc)) {
                const auto& entryPath = entry.path();
                const std::string name = entryPath.filename().string();
                if (!name.empty() && name[0] == '.') {
                    continue;
                }

                const auto relPath = std::filesystem::relative(entryPath, config.viewsDir, iterEc);

                if (entry.is_directory()) {
                    if (latexInfo.isInternalLatexDir(entryPath)) {
                        // Still copy non-tex static assets (like figures/images) inside internal LaTeX dirs
                        for (const auto& subEntry : std::filesystem::recursive_directory_iterator(entryPath, iterEc)) {
                            if (!subEntry.is_regular_file()) {
                                continue;
                            }
                            const std::string subExt = core::PathUtils::toLower(subEntry.path().extension().string());
                            if (subExt == ".tex" || isIgnoredAuxiliaryFile(subEntry.path())) {
                                continue;
                            }
                            const auto subRel = std::filesystem::relative(subEntry.path(), config.viewsDir, iterEc);
                            tree.addStaticAsset(subEntry.path(), subRel);
                        }
                        continue;
                    }

                    auto dirNode = std::make_unique<model::Node>();
                    dirNode->kind = model::NodeKind::Directory;
                    dirNode->slug = name;
                    dirNode->displayTitle = core::PathUtils::cleanDisplayName(name);
                    dirNode->sourcePath = entryPath;
                    dirNode->relativePath = relPath;
                    dirNode->outputRelativePath = relPath / "index.html";
                    dirNode->url = core::PathUtils::toWebUrl(relPath, true);
                    dirNode->parent = &parentNode;

                    scanDir(entryPath, *dirNode);
                    parentNode.children.push_back(std::move(dirNode));
                } else if (entry.is_regular_file()) {
                    if (isIgnoredAuxiliaryFile(entryPath)) {
                        continue;
                    }

                    const model::DocumentFormat format = detectFormat(entryPath);
                    if (format == model::DocumentFormat::None) {
                        // Static file inside views/ (e.g. image, PDF, diagram) -> copy to output
                        tree.addStaticAsset(entryPath, relPath);
                        continue;
                    }

                    if (format == model::DocumentFormat::Latex && latexInfo.isSubTexFile(entryPath)) {
                        continue;
                    }
                    if (format == model::DocumentFormat::Pdf) {
                        if (latexInfo.isSiblingLatexPdf(entryPath)) {
                            continue;
                        }
                        if (latexInfo.isReferencedLatexAsset(entryPath)) {
                            tree.addStaticAsset(entryPath, relPath);
                            continue;
                        }
                    }

                    const std::string stem = entryPath.stem().string();
                    if (format != model::DocumentFormat::Pdf && isCustomIndexStem(stem)) {
                        parentNode.indexIntroSourcePath = entryPath;
                        parentNode.indexIntroFormat = format;
                        continue;
                    }

                    auto docNode = std::make_unique<model::Node>();
                    docNode->kind = model::NodeKind::Document;
                    docNode->format = format;
                    docNode->slug = stem;
                    docNode->displayTitle = core::PathUtils::cleanDisplayName(stem);
                    docNode->sourcePath = entryPath;
                    docNode->relativePath = relPath;

                    std::filesystem::path outRel = relPath;
                    outRel.replace_extension(".html");
                    docNode->outputRelativePath = outRel;
                    docNode->url = core::PathUtils::toWebUrl(outRel, false);
                    docNode->parent = &parentNode;

                    parentNode.children.push_back(std::move(docNode));
                }
            }
        };

    scanDir(config.viewsDir, *tree.root());
    tree.sortRecursive();
    return tree;
}

} // namespace wikib::scanner
