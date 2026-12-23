#pragma once

/**
 * @file NativeLatexConverter.hpp
 * @brief Conversor nativo de LaTeX a HTML escrito íntegramente en C++20.
 */

#include "wikib/parser/ParsedContent.hpp"

#include <filesystem>
#include <string>
#include <string_view>

namespace wikib::latex {

/**
 * @brief Conversor de respaldo cuando no hay motor LaTeX del sistema o se elige `latex_mode = native`.
 *
 * Soporta secciones y formato anidado con llaves balanceadas, matemáticas `$...$`/`$$...$$`,
 * listas anidadas (`itemize`/`enumerate`), citas (`quote`/`quotation`), bloques de código
 * (`verbatim`/`lstlisting`) y tablas mediante `LatexTableRenderer`.
 */
class NativeLatexConverter {
public:
    /// Resuelve inclusiones de un `.tex` raíz y lo convierte a `ParsedContent`.
    static parser::ParsedContent convertFile(const std::filesystem::path& rootTexPath);

    /// Convierte código fuente LaTeX ya expandido a `ParsedContent`.
    static parser::ParsedContent convertSource(const std::string& latexSource);

    /// Convierte comandos LaTeX en línea (formato, enlaces, escapes, comillas, matemáticas) a HTML.
    static std::string convertInline(std::string_view text);
};

} // namespace wikib::latex
