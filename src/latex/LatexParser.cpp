/**
 * @file LatexParser.cpp
 * @brief Orquestación del parseo de archivos `.tex` según `latex_mode`.
 */

#include "wikib/latex/LatexParser.hpp"

#include "wikib/core/Logger.hpp"
#include "wikib/latex/NativeLatexConverter.hpp"
#include "wikib/latex/SystemLatexCompiler.hpp"

namespace wikib::latex {

parser::ParsedContent LatexParser::parse(const std::filesystem::path& sourcePath,
                                         const std::filesystem::path& relativeOutputPath,
                                         const core::Config& config) const {
    if (config.latexMode == core::LatexMode::Native) {
        core::Logger::debug("Usando conversor LaTeX nativo para: " + sourcePath.string());
        return NativeLatexConverter::convertFile(sourcePath);
    }

    // En modo Auto o System se intenta primero el compilador del sistema operativo
    if (auto compiled = SystemLatexCompiler::compile(sourcePath, relativeOutputPath, config)) {
        return std::move(*compiled);
    }

    if (config.latexMode == core::LatexMode::System) {
        core::Logger::error("Modo latex_mode=system falló para: " + sourcePath.string() +
                            ". Usando conversor nativo como respaldo.");
    } else {
        core::Logger::info("Usando conversor LaTeX nativo (fallback) para: " + sourcePath.string());
    }

    return NativeLatexConverter::convertFile(sourcePath);
}

} // namespace wikib::latex
