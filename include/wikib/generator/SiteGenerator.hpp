#pragma once

#include "wikib/core/Config.hpp"
#include "wikib/parser/ParserRegistry.hpp"

#include <cstddef>

namespace wikib::generator {

struct BuildStats {
    std::size_t directoriesGenerated = 0;
    std::size_t documentsGenerated = 0;
    std::size_t assetsCopied = 0;
    bool success = false;
};

class SiteGenerator {
public:
    explicit SiteGenerator(core::Config config);

    BuildStats build() const;

private:
    std::string loadTemplateOrDefault(const std::filesystem::path& path,
                                      const std::string& fallback) const;

    core::Config m_config;
    parser::ParserRegistry m_registry;
};

} // namespace wikib::generator
