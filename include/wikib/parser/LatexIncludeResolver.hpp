#pragma once

#include <filesystem>
#include <string>
#include <unordered_set>

namespace wikib::parser {

class LatexIncludeResolver {
public:
    /// Recursively expands \input{...}, \include{...}, and \subfile{...} in a root .tex file.
    static std::string resolve(const std::filesystem::path& rootTexPath);

private:
    static std::string resolveRecursive(const std::filesystem::path& rootDir,
                                        const std::filesystem::path& currentFile,
                                        std::unordered_set<std::string>& activeStack);
};

} // namespace wikib::parser
