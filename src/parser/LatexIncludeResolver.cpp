#include "wikib/parser/LatexIncludeResolver.hpp"

#include "wikib/core/Logger.hpp"
#include "wikib/core/PathUtils.hpp"

#include <regex>
#include <sstream>
#include <vector>

namespace wikib::parser {

namespace {

std::string normalizePathKey(const std::filesystem::path& path) {
    std::error_code ec;
    auto canonical = std::filesystem::weakly_canonical(path, ec);
    return ec ? path.lexically_normal().generic_string() : canonical.generic_string();
}

} // namespace

std::string LatexIncludeResolver::resolve(const std::filesystem::path& rootTexPath) {
    std::unordered_set<std::string> activeStack;
    return resolveRecursive(rootTexPath.parent_path(), rootTexPath, activeStack);
}

std::string LatexIncludeResolver::resolveRecursive(const std::filesystem::path& rootDir,
                                                   const std::filesystem::path& currentFile,
                                                   std::unordered_set<std::string>& activeStack) {
    const std::string key = normalizePathKey(currentFile);
    if (!activeStack.insert(key).second) {
        core::Logger::warn("Ciclo detectado en includes de LaTeX: " + currentFile.string());
        return {};
    }

    const std::string content = core::PathUtils::readFile(currentFile);
    const auto currentDir = currentFile.parent_path();

    static const std::regex includeRe(R"(\\(?:input|include|subfile)\s*\{([^}]+)\})");

    std::istringstream in(content);
    std::ostringstream out;
    std::string line;

    while (std::getline(in, line)) {
        // Ignore commented-out includes
        std::string activePart = line;
        for (std::size_t i = 0; i < line.size(); ++i) {
            if (line[i] == '%' && (i == 0 || line[i - 1] != '\\')) {
                activePart = line.substr(0, i);
                break;
            }
        }

        std::smatch m;
        if (std::regex_search(activePart, m, includeRe)) {
            const std::string target = core::PathUtils::trim(m[1].str());
            std::vector<std::filesystem::path> candidates = {
                rootDir / target,
                rootDir / (target + ".tex"),
                currentDir / target,
                currentDir / (target + ".tex")
            };

            bool resolved = false;
            for (const auto& candidate : candidates) {
                std::error_code ec;
                if (std::filesystem::exists(candidate, ec) && std::filesystem::is_regular_file(candidate, ec)) {
                    out << resolveRecursive(rootDir, candidate, activeStack) << '\n';
                    resolved = true;
                    break;
                }
            }
            if (!resolved) {
                core::Logger::warn("No se encontró subarchivo LaTeX '" + target + "' desde " + currentFile.string());
                out << line << '\n';
            }
        } else {
            out << line << '\n';
        }
    }

    activeStack.erase(key);
    return out.str();
}

} // namespace wikib::parser
