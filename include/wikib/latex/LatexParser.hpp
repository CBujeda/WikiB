#pragma once

/**
 * @file LatexParser.hpp
 * @brief Adaptador de `IParser` que orquesta la compilación LaTeX de sistema y el conversor nativo.
 */

#include "wikib/parser/IParser.hpp"

namespace wikib::latex {

/**
 * @brief Parser registrado para `DocumentFormat::Latex` en `ParserRegistry`.
 */
class LatexParser final : public parser::IParser {
public:
    /// Parsea un archivo `.tex` respetando `config.latexMode` (`auto`, `system` o `native`).
    parser::ParsedContent parse(const std::filesystem::path& sourcePath,
                                const std::filesystem::path& relativeOutputPath,
                                const core::Config& config) const override;
};

} // namespace wikib::latex
