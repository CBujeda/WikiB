/**
 * @file LatexDependencyScanner.cpp
 * @brief Implementación del escáner de dependencias para proyectos LaTeX multiarchivo.
 */

#include "wikib/latex/LatexDependencyScanner.hpp"

#include "wikib/core/Logger.hpp"
#include "wikib/core/PathUtils.hpp"
#include "wikib/latex/LatexTextUtils.hpp"

#include <cctype>
#include <vector>

namespace wikib::latex {

namespace {

bool isWikiDocumentExtension(const std::string& extLower) {
    return extLower == ".md" || extLower == ".html" || extLower == ".htm" || extLower == ".txt";
}

} // namespace

std::string LatexDependencyScanner::normalizeKey(const std::filesystem::path& path) {
    std::error_code ec;
    auto canonical = std::filesystem::weakly_canonical(path, ec);
    return ec ? path.lexically_normal().generic_string() : canonical.generic_string();
}

bool LatexScanResult::isSubTexFile(const std::filesystem::path& path) const {
    std::error_code ec;
    auto canonical = std::filesystem::weakly_canonical(path, ec);
    const std::string key = ec ? path.lexically_normal().generic_string() : canonical.generic_string();
    return subTexFiles.contains(key);
}

bool LatexScanResult::isInternalLatexDir(const std::filesystem::path& path) const {
    std::error_code ec;
    auto canonical = std::filesystem::weakly_canonical(path, ec);
    const std::string key = ec ? path.lexically_normal().generic_string() : canonical.generic_string();
    return internalLatexDirs.contains(key);
}

bool LatexScanResult::isReferencedLatexAsset(const std::filesystem::path& path) const {
    std::error_code ec;
    auto canonical = std::filesystem::weakly_canonical(path, ec);
    const std::string key = ec ? path.lexically_normal().generic_string() : canonical.generic_string();
    return referencedLatexAssets.contains(key);
}

bool LatexScanResult::isSiblingLatexPdf(const std::filesystem::path& path) const {
    std::error_code ec;
    auto canonical = std::filesystem::weakly_canonical(path, ec);
    const std::string key = ec ? path.lexically_normal().generic_string() : canonical.generic_string();
    return siblingLatexPdfs.contains(key);
}

bool LatexDependencyScanner::hasDocumentClass(const std::string& content) {
    const std::string clean = LatexTextUtils::stripComments(content);
    const std::string_view needle = "\\documentclass";

    std::size_t pos = 0;
    while ((pos = clean.find(needle, pos)) != std::string::npos) {
        const std::size_t after = pos + needle.size();
        if (after >= clean.size() || !std::isalpha(static_cast<unsigned char>(clean[after]))) {
            return true;
        }
        pos = after;
    }
    return false;
}

void LatexDependencyScanner::collectIncludesRecursive(const std::filesystem::path& rootDir,
                                                      const std::filesystem::path& currentFile,
                                                      std::unordered_set<std::string>& visited,
                                                      std::unordered_set<std::string>& subTexFiles,
                                                      std::unordered_set<std::string>& referencedLatexAssets) {
    const std::string currentKey = normalizeKey(currentFile);
    if (!visited.insert(currentKey).second) {
        return;
    }

    const std::string content = LatexTextUtils::stripComments(core::PathUtils::readFile(currentFile));
    if (content.empty()) {
        return;
    }

    const auto targets = LatexTextUtils::extractIncludeTargets(content);
    const auto currentDir = currentFile.parent_path();

    for (const auto& target : targets) {
        const std::vector<std::filesystem::path> candidates = {
            rootDir / target,
            rootDir / (target + ".tex"),
            currentDir / target,
            currentDir / (target + ".tex")
        };

        for (const auto& candidate : candidates) {
            std::error_code ec;
            if (std::filesystem::exists(candidate, ec) && std::filesystem::is_regular_file(candidate, ec)) {
                const std::string depKey = normalizeKey(candidate);
                subTexFiles.insert(depKey);
                core::Logger::debug("Subarchivo LaTeX detectado: " + candidate.string());
                collectIncludesRecursive(rootDir, candidate, visited, subTexFiles, referencedLatexAssets);
                break;
            }
        }
    }

    // Registrar figuras PDF referenciadas mediante \includegraphics para que no se publiquen como páginas sueltas
    const auto graphicsTargets = LatexTextUtils::extractGraphicsTargets(content);
    for (const auto& target : graphicsTargets) {
        const std::vector<std::filesystem::path> candidates = {
            rootDir / target,
            rootDir / (target + ".pdf"),
            currentDir / target,
            currentDir / (target + ".pdf")
        };

        for (const auto& candidate : candidates) {
            std::error_code ec;
            if (std::filesystem::exists(candidate, ec) && std::filesystem::is_regular_file(candidate, ec)) {
                const std::string ext = core::PathUtils::toLower(candidate.extension().string());
                if (ext == ".pdf") {
                    referencedLatexAssets.insert(normalizeKey(candidate));
                    core::Logger::debug("Figura PDF referenciada por LaTeX: " + candidate.string());
                }
                break;
            }
        }
    }
}

LatexScanResult LatexDependencyScanner::scan(const std::filesystem::path& viewsDir) {
    LatexScanResult result;
    std::error_code ec;
    if (!std::filesystem::exists(viewsDir, ec)) {
        return result;
    }

    std::vector<std::filesystem::path> allTexFiles;
    std::vector<std::filesystem::path> allDirs;

    for (const auto& entry : std::filesystem::recursive_directory_iterator(viewsDir, ec)) {
        if (entry.is_directory()) {
            allDirs.push_back(entry.path());
            continue;
        }
        if (!entry.is_regular_file()) {
            continue;
        }
        const std::string ext = core::PathUtils::toLower(entry.path().extension().string());
        if (ext == ".tex") {
            allTexFiles.push_back(entry.path());
        }
    }

    // Pasada 1: identificar archivos .tex raíz (\documentclass) y recolectar sus inclusiones recursivas
    std::vector<std::filesystem::path> rootTexPaths;
    for (const auto& texFile : allTexFiles) {
        const std::string content = core::PathUtils::readFile(texFile);
        if (hasDocumentClass(content)) {
            result.rootTexFiles.insert(normalizeKey(texFile));
            rootTexPaths.push_back(texFile);
        }
    }

    for (const auto& rootFile : rootTexPaths) {
        std::unordered_set<std::string> visited;
        collectIncludesRecursive(rootFile.parent_path(), rootFile, visited,
                                 result.subTexFiles, result.referencedLatexAssets);

        // Si existe un PDF hermano con el mismo nombre base que el .tex raíz, evitar colisión de salida
        const auto siblingPdf = rootFile.parent_path() / (rootFile.stem().string() + ".pdf");
        if (std::filesystem::exists(siblingPdf, ec) && std::filesystem::is_regular_file(siblingPdf, ec)) {
            result.siblingLatexPdfs.insert(normalizeKey(siblingPdf));
            core::Logger::debug("PDF hermano de archivo .tex raíz detectado: " + siblingPdf.string());
        }
    }

    // Pasada 2: cualquier .tex sin \documentclass bajo la carpeta de un .tex raíz también se trata como subarchivo
    for (const auto& texFile : allTexFiles) {
        const std::string key = normalizeKey(texFile);
        if (result.rootTexFiles.contains(key) || result.subTexFiles.contains(key)) {
            continue;
        }
        for (const auto& rootFile : rootTexPaths) {
            const std::string rootDirStr = normalizeKey(rootFile.parent_path()) + "/";
            if (key.starts_with(rootDirStr)) {
                result.subTexFiles.insert(key);
                break;
            }
        }
    }

    // Pasada 3: marcar subcarpetas internas bajo un proyecto LaTeX que no contengan páginas wiki independientes
    for (const auto& dir : allDirs) {
        const std::string dirKey = normalizeKey(dir);
        bool insideLatexProject = false;
        for (const auto& rootFile : rootTexPaths) {
            const std::string rootDirStr = normalizeKey(rootFile.parent_path()) + "/";
            if (dirKey.starts_with(rootDirStr)) {
                insideLatexProject = true;
                break;
            }
        }
        if (!insideLatexProject) {
            continue;
        }

        bool hasStandaloneWikiPage = false;
        for (const auto& entry : std::filesystem::recursive_directory_iterator(dir, ec)) {
            if (!entry.is_regular_file()) {
                continue;
            }
            const std::string ext = core::PathUtils::toLower(entry.path().extension().string());
            if (isWikiDocumentExtension(ext)) {
                hasStandaloneWikiPage = true;
                break;
            }
            if (ext == ".tex" && result.rootTexFiles.contains(normalizeKey(entry.path()))) {
                hasStandaloneWikiPage = true;
                break;
            }
            if (ext == ".pdf") {
                const std::string pdfKey = normalizeKey(entry.path());
                if (!result.referencedLatexAssets.contains(pdfKey) &&
                    !result.siblingLatexPdfs.contains(pdfKey)) {
                    hasStandaloneWikiPage = true;
                    break;
                }
            }
        }

        if (!hasStandaloneWikiPage) {
            result.internalLatexDirs.insert(dirKey);
            core::Logger::debug("Subcarpeta interna de proyecto LaTeX ignorada para índices: " + dir.string());
        }
    }

    return result;
}

} // namespace wikib::latex
