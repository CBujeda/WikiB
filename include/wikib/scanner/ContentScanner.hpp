#pragma once

#include "wikib/core/Config.hpp"
#include "wikib/model/SiteTree.hpp"

namespace wikib::scanner {

class ContentScanner {
public:
    /// Scans `config.viewsDir` and builds a sorted SiteTree of directories, documents, and static assets.
    static model::SiteTree scan(const core::Config& config);

private:
    static model::DocumentFormat detectFormat(const std::filesystem::path& path);
    static bool isCustomIndexStem(const std::string& stem);
    static bool isIgnoredAuxiliaryFile(const std::filesystem::path& path);
};

} // namespace wikib::scanner
