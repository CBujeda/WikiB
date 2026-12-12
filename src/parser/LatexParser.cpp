#include "wikib/parser/LatexParser.hpp"

#include "wikib/core/Logger.hpp"
#include "wikib/parser/NativeLatexConverter.hpp"
#include "wikib/parser/SystemLatexCompiler.hpp"

namespace wikib::parser {

ParsedContent LatexParser::parse(const std::filesystem::path& sourcePath,
                                 const std::filesystem::path& relativeOutputPath,
                                 const core::Config& config) const {
    if (config.latexMode == core::LatexMode::Native) {
        core::Logger::debug("Usando conversor LaTeX nativo para: " + sourcePath.string());
        return NativeLatexConverter::convertFile(sourcePath);
    }

    // Auto or System mode: try system LaTeX compiler first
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

} // namespace wikib::parser
