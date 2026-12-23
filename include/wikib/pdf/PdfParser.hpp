#pragma once

/**
 * @file PdfParser.hpp
 * @brief Parser para documentos `.pdf` independientes dentro de `views/`.
 */

#include "wikib/parser/IParser.hpp"

namespace wikib::pdf {

/**
 * @brief Genera la página HTML con visor incrustado y declara el `.pdf` original como archivo acompañante.
 *
 * El parseo es puro (no escribe en disco); `generator::AssetCopier` copia el archivo `.pdf`
 * declarado en `ParsedContent::companionFiles` durante la fase de generación.
 */
class PdfParser final : public parser::IParser {
public:
    /// Construye la página HTML con visor PDF para un archivo `.pdf` independiente.
    parser::ParsedContent parse(const std::filesystem::path& sourcePath,
                                const std::filesystem::path& relativeOutputPath,
                                const core::Config& config) const override;
};

} // namespace wikib::pdf
