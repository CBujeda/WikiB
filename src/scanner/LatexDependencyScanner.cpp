#include "wikib/scanner/LatexDependencyScanner.hpp"

#include "wikib/core/Logger.hpp"
#include "wikib/core/PathUtils.hpp"

#include <regex>
#include <sstream>
#include <vector>

namespace wikib::scanner {

namespace {

std::string stripLatexComments(const std::string& content) {
    std::istringstream in(content);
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

bool LatexDependencyScanner::hasDocumentClass(const std::string& content) {
    const std::string clean = stripLatexComments(content);
    static const std::regex docClassRe(R"(\\documentclass\b)");
    return std::regex_search(clean, docClassRe);
}

void LatexDependencyScanner::collectIncludesRecursive(const std::filesystem::path& rootDir,
                                                      const std::filesystem::path& currentFile,
                                                      std::unordered_set<std::string>& visited,
                                                      std::unordered_set<std::string>& subTexFiles) {
    const std::string currentKey = normalizeKey(currentFile);
    if (!visited.insert(currentKey).second) {
        return;
    }

    const std::string content = stripLatexComments(core::PathUtils::readFile(currentFile));
    if (content.empty()) {
        return;
    }

    static const std::regex includeRe(R"(\\(?:input|include|subfile)\s*\{([^}]+)\})");
    auto begin = std::sregex_iterator(content.begin(), content.end(), includeRe);
    auto end = std::sregex_iterator();

    const auto currentDir = currentFile.parent_path();

    for (auto it = begin; it != end; ++it) {
        std::string target = core::PathUtils::trim((*it)[1].str());
        if (target.empty()) {
            continue;
        }

        std::vector<std::filesystem::path> candidates;
        candidates.push_back(rootDir / target);
        candidates.push_back(rootDir / (target + ".tex"));
        candidates.push_back(currentDir / target);
        candidates.push_back(currentDir / (target + ".tex"));

        for (const auto& candidate : candidates) {
            std::error_code ec;
            if (std::filesystem::exists(candidate, ec) && std::filesystem::is_regular_file(candidate, ec)) {
                const std::string depKey = normalizeKey(candidate);
                subTexFiles.insert(depKey);
                core::Logger::debug("Subarchivo LaTeX detectado: " + candidate.string());
                collectIncludesRecursive(rootDir, candidate, visited, subTexFiles);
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

    // Pass 1: Identify root .tex files (\documentclass) and collect all recursive includes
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
        collectIncludesRecursive(rootFile.parent_path(), rootFile, visited, result.subTexFiles);
    }

    // Pass 2: Any .tex without \documentclass living inside the directory tree of a root .tex is also a subfile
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

    // Pass 3: Mark subdirectories under a root .tex folder that contain NO standalone wiki pages as internal LaTeX dirs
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
        }

        if (!hasStandaloneWikiPage) {
            result.internalLatexDirs.insert(dirKey);
            core::Logger::debug("Subcarpeta interna de proyecto LaTeX ignorada para índices: " + dir.string());
        }
    }

    return result;
}

} // namespace wikib::scanner
