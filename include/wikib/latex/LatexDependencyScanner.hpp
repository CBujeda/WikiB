#pragma once

/**
 * @file LatexDependencyScanner.hpp
 * @brief Clasifica proyectos LaTeX multiarchivo dentro del árbol `views/`.
 */

#include <filesystem>
#include <string>
#include <unordered_set>

namespace wikib::latex {

/**
 * @brief Resultado del escaneo de dependencias LaTeX en `views/`.
 */
struct LatexScanResult {
    /// Rutas canónicas de archivos `.tex` raíz (contienen `\documentclass`).
    std::unordered_set<std::string> rootTexFiles;

    /// Rutas canónicas de subarchivos `.tex` incluidos por un documento raíz o sin `\documentclass` dentro de un proyecto TeX.
    std::unordered_set<std::string> subTexFiles;

    /// Carpetas internas de proyectos LaTeX (por ejemplo `secciones/`, `figuras/`) sin páginas wiki independientes.
    std::unordered_set<std::string> internalLatexDirs;

    /// Rutas canónicas de archivos `.pdf` referenciados como figuras mediante `\includegraphics{...}`.
    std::unordered_set<std::string> referencedLatexAssets;

    /// Rutas canónicas de archivos `.pdf` hermanos de un `.tex` raíz (`tema.tex` + `tema.pdf`).
    std::unordered_set<std::string> siblingLatexPdfs;

    /// Indica si la ruta corresponde a un subarchivo `.tex` que no debe publicarse como página suelta.
    bool isSubTexFile(const std::filesystem::path& path) const;

    /// Indica si la carpeta pertenece únicamente a los internos de un proyecto LaTeX.
    bool isInternalLatexDir(const std::filesystem::path& path) const;

    /// Indica si el archivo es una figura PDF referenciada desde un documento `.tex`.
    bool isReferencedLatexAsset(const std::filesystem::path& path) const;

    /// Indica si el PDF tiene un archivo `.tex` raíz hermano con el mismo nombre base.
    bool isSiblingLatexPdf(const std::filesystem::path& path) const;
};

/**
 * @brief Escáner que distingue documentos `.tex` raíz, subarchivos incluidos y carpetas auxiliares.
 */
class LatexDependencyScanner {
public:
    /// Recorre `viewsDir` y clasifica los archivos y subcarpetas LaTeX.
    static LatexScanResult scan(const std::filesystem::path& viewsDir);

    /// Comprueba si el contenido `.tex` declara `\documentclass` fuera de comentarios.
    static bool hasDocumentClass(const std::string& content);

private:
    /// Normaliza una ruta para usarla como clave única en conjuntos hash.
    static std::string normalizeKey(const std::filesystem::path& path);

    /// Recolecta recursivamente las inclusiones y figuras PDF de un archivo `.tex`.
    static void collectIncludesRecursive(const std::filesystem::path& rootDir,
                                         const std::filesystem::path& currentFile,
                                         std::unordered_set<std::string>& visited,
                                         std::unordered_set<std::string>& subTexFiles,
                                         std::unordered_set<std::string>& referencedLatexAssets);
};

} // namespace wikib::latex
