#pragma once

#include "wikib/core/Config.hpp"
#include "wikib/model/SiteTree.hpp"

#include <cstddef>

namespace wikib::generator {

class AssetCopier {
public:
    /// Copies global assets (`config.assetsDir` -> `config.outputDir/assets`) and view-local static files.
    /// Returns the number of copied files.
    static std::size_t copyAll(const core::Config& config, const model::SiteTree& tree);
};

} // namespace wikib::generator
