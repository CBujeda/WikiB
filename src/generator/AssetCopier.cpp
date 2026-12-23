#include "wikib/generator/AssetCopier.hpp"

#include "wikib/core/Logger.hpp"

namespace wikib::generator {

std::size_t AssetCopier::copyAll(const core::Config& config, const model::SiteTree& tree) {
    std::size_t copied = 0;
    std::error_code ec;

    // 1. Copy global assets folder -> <outputDir>/assets
    if (std::filesystem::exists(config.assetsDir, ec) && std::filesystem::is_directory(config.assetsDir, ec)) {
        const auto destAssetsRoot = config.outputDir / "assets";
        for (const auto& entry : std::filesystem::recursive_directory_iterator(config.assetsDir, ec)) {
            if (!entry.is_regular_file()) {
                continue;
            }
            const auto rel = std::filesystem::relative(entry.path(), config.assetsDir, ec);
            const auto dest = destAssetsRoot / rel;
            if (dest.has_parent_path()) {
                std::filesystem::create_directories(dest.parent_path(), ec);
            }
            std::filesystem::copy_file(entry.path(), dest,
                                       std::filesystem::copy_options::overwrite_existing, ec);
            if (!ec) {
                ++copied;
            } else {
                core::Logger::warn("No se pudo copiar asset: " + entry.path().string());
            }
        }
    }

    // 2. Copy static assets discovered inside views/ (images, pdfs, figures, etc.)
    for (const auto& asset : tree.staticAssets()) {
        const auto dest = config.outputDir / asset.outputRelativePath;
        if (dest.has_parent_path()) {
            std::filesystem::create_directories(dest.parent_path(), ec);
        }
        std::filesystem::copy_file(asset.sourcePath, dest,
                                   std::filesystem::copy_options::overwrite_existing, ec);
        if (!ec) {
            ++copied;
        } else {
            core::Logger::warn("No se pudo copiar recurso estático: " + asset.sourcePath.string());
        }
    }

    // 3. Copiar archivos acompañantes declarados por los parsers (por ejemplo PDFs de PdfParser)
    tree.forEachNode([&](const model::Node& node) {
        for (const auto& companion : node.companionFiles) {
            const auto dest = config.outputDir / companion.outputRelativePath;
            if (dest.has_parent_path()) {
                std::filesystem::create_directories(dest.parent_path(), ec);
            }
            std::filesystem::copy_file(companion.sourcePath, dest,
                                       std::filesystem::copy_options::overwrite_existing, ec);
            if (!ec) {
                ++copied;
            } else {
                core::Logger::warn("No se pudo copiar archivo acompañante: " + companion.sourcePath.string());
            }
        }
    });

    return copied;
}

} // namespace wikib::generator
