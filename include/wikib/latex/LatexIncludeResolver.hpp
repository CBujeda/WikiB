#pragma once

/**
 * @file LatexIncludeResolver.hpp
 * @brief Expande de forma recursiva las directivas `\input`, `\include` y `\subfile`.
 */

#include <filesystem>
#include <string>
#include <unordered_set>

namespace wikib::latex {

/**
 * @brief Resuelve inclusiones entre archivos `.tex` evitando ciclos infinitos.
 */
class LatexIncludeResolver {
public:
    /// Expande recursivamente `\input{...}`, `\include{...}` y `\subfile{...}` desde el archivo raíz.
    static std::string resolve(const std::filesystem::path& rootTexPath);

private:
    /// Implementación recursiva que mantiene la pila de archivos activos para detectar ciclos.
    static std::string resolveRecursive(const std::filesystem::path& rootDir,
                                        const std::filesystem::path& currentFile,
                                        std::unordered_set<std::string>& activeStack);
};

} // namespace wikib::latex
