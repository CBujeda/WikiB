#pragma once

/**
 * @file SystemLatexCompiler.hpp
 * @brief Integración con los motores LaTeX instalados en el sistema operativo.
 */

#include "wikib/core/Config.hpp"
#include "wikib/parser/ParsedContent.hpp"

#include <filesystem>
#include <optional>
#include <string>

namespace wikib::latex {

/**
 * @brief Compila documentos `.tex` mediante `make4ht`, `htlatex`, `pdflatex`, `lualatex` o `xelatex`.
 *
 * Detecta automáticamente si el documento requiere LuaLaTeX o XeLaTeX, genera un PDF acompañante
 * cuando procede y extrae el `<body>` HTML de forma iterativa sin `std::regex`.
 */
class SystemLatexCompiler {
public:
    /// Comprueba si un ejecutable existe y es ejecutable en `PATH`.
    static bool isCommandAvailable(const std::string& command);

    /// Selecciona el mejor motor disponible según `preferredCommand` (`"auto"` o binario explícito).
    static std::optional<std::string> detectEngine(const std::string& preferredCommand);

    /**
     * @brief Detecta el motor requerido por el código fuente `.tex`.
     * @return `"lualatex"`, `"xelatex"`, `"pdflatex"`, `"unicode"` o `std::nullopt`.
     */
    static std::optional<std::string> detectRequiredTexEngineFromSource(const std::string& texContent);

    /// Compila un archivo `.tex` raíz usando el motor del sistema. Devuelve `std::nullopt` si falla o no hay motor.
    static std::optional<parser::ParsedContent> compile(const std::filesystem::path& rootTexPath,
                                                        const std::filesystem::path& relativeOutputPath,
                                                        const core::Config& config);
};

} // namespace wikib::latex
