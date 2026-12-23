#pragma once

/**
 * @file LatexTextUtils.hpp
 * @brief Utilidades léxicas y de análisis de texto compartidas por todo el subsistema LaTeX.
 *
 * Centraliza operaciones sin `std::regex` sobre documentos completos (llaves balanceadas,
 * eliminación de comentarios, extracción de títulos, detección de motor TeX y búsqueda
 * de directivas `\input`/`\include`/`\subfile`).
 */

#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace wikib::latex {

/**
 * @brief Conjunto de utilidades estáticas para inspeccionar y limpiar código fuente LaTeX.
 */
class LatexTextUtils {
public:
    /// Indica si el carácter en `pos` está escapado por un número impar de barras invertidas (`\`).
    static bool isEscaped(std::string_view text, std::size_t pos);

    /// Devuelve la posición de la llave `}` que cierra la `{` en `openPos`, o `npos` si no existe.
    static std::size_t findMatchingBrace(std::string_view text, std::size_t openPos);

    /// Devuelve la posición del corchete `]` que cierra el `[` en `openPos`, o `npos` si no existe.
    static std::size_t findMatchingBracket(std::string_view text, std::size_t openPos);

    /// Avanza `pos` saltando espacios en blanco ASCII y devuelve el primer índice no espacio.
    static std::size_t skipWhitespace(std::string_view text, std::size_t pos);

    /// Elimina comentarios `% ...` respetando `\%` escapados.
    static std::string stripComments(std::string_view latexSource);

    /// Limpia el contenido interno de `\title{...}` (saltos `\\`, envoltorios simples, escapes y espacios).
    static std::string cleanTitleText(std::string_view rawTitle);

    /// Extrae y limpia el argumento de `\title{...}` de un documento LaTeX (soporta llaves anidadas).
    static std::string extractTitle(std::string_view latexSource);

    /**
     * @brief Detecta si un documento `.tex` requiere un motor TeX concreto.
     *
     * Inspecciona primero las directivas mágicas `% !TEX [TS-]program = ...` en las
     * primeras 20 líneas y después el uso de paquetes/primitivas en el código sin comentarios.
     *
     * @return `"lualatex"`, `"xelatex"`, `"pdflatex"`, `"unicode"` (si usa `fontspec`/`polyglossia`/
     *         `unicode-math`/`\set*font` sin fijar motor) o `std::nullopt`.
     */
    static std::optional<std::string> detectRequiredEngine(std::string_view latexSource);

    /// Indica si el documento requiere más de una pasada de compilación (`\tableofcontents`, `\ref`, `\cite`, `\makeindex`).
    static bool needsMultiplePasses(std::string_view latexSource);

    /// Extrae de forma iterativa las rutas referenciadas por `\input{...}`, `\include{...}` y `\subfile{...}`.
    static std::vector<std::string> extractIncludeTargets(std::string_view uncommentedSource);

    /// Extrae de forma iterativa las rutas referenciadas por `\includegraphics[...]{...}`.
    static std::vector<std::string> extractGraphicsTargets(std::string_view uncommentedSource);
};

} // namespace wikib::latex
