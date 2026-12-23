/**
 * @file LatexIncludeResolver.cpp
 * @brief Implementación de la expansión recursiva de `\input`, `\include` y `\subfile`.
 */

#include "wikib/latex/LatexIncludeResolver.hpp"

#include "wikib/core/Logger.hpp"
#include "wikib/core/PathUtils.hpp"
#include "wikib/latex/LatexTextUtils.hpp"

#include <sstream>
#include <vector>

namespace wikib::latex {

namespace {

/// Normaliza una ruta para detectar ciclos incluso si se referencia con `./` o `../`.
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

    std::istringstream in(content);
    std::ostringstream out;
    std::string line;

    while (std::getline(in, line)) {
        // Descartar comentarios en la línea antes de buscar directivas de inclusión
        const std::string activePart = LatexTextUtils::stripComments(line);
        const auto targets = LatexTextUtils::extractIncludeTargets(activePart);

        if (targets.empty()) {
            out << line << '\n';
            continue;
        }

        bool anyResolved = false;
        for (const auto& target : targets) {
            const std::vector<std::filesystem::path> candidates = {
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
                    anyResolved = true;
                    break;
                }
            }
            if (!resolved) {
                core::Logger::warn("No se encontró subarchivo LaTeX '" + target + "' desde " + currentFile.string());
            }
        }

        if (!anyResolved) {
            out << line << '\n';
        }
    }

    activeStack.erase(key);
    return out.str();
}

} // namespace wikib::latex
