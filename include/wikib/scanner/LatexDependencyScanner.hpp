#pragma once

#include <filesystem>
#include <string>
#include <unordered_set>

namespace wikib::scanner {

struct LatexScanResult {
    /// Canonical/weakly-canonical paths of root .tex files (containing \documentclass).
    std::unordered_set<std::string> rootTexFiles;

    /// Canonical/weakly-canonical paths of .tex subfiles included by a root or lacking \documentclass inside a TeX project.
    std::unordered_set<std::string> subTexFiles;

    /// Directories that belong exclusively to LaTeX project internals (e.g. sections/, figures/) and have no standalone wiki pages.
    std::unordered_set<std::string> internalLatexDirs;

    bool isSubTexFile(const std::filesystem::path& path) const;
    bool isInternalLatexDir(const std::filesystem::path& path) const;
};

class LatexDependencyScanner {
public:
    /// Scans `viewsDir` to classify root .tex files, included subfiles, and internal LaTeX folders.
    static LatexScanResult scan(const std::filesystem::path& viewsDir);

    /// Checks whether a .tex file content contains an uncommented \documentclass command.
    static bool hasDocumentClass(const std::string& content);

private:
    static std::string normalizeKey(const std::filesystem::path& path);
    static void collectIncludesRecursive(const std::filesystem::path& rootDir,
                                         const std::filesystem::path& currentFile,
                                         std::unordered_set<std::string>& visited,
                                         std::unordered_set<std::string>& subTexFiles);
};

} // namespace wikib::scanner
