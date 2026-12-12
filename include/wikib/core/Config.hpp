#pragma once

#include <filesystem>
#include <string>

namespace wikib::core {

enum class LatexMode {
    Auto,     // Uses system LaTeX compiler if installed, falls back to native C++ converter
    System,   // Forces system LaTeX compiler (make4ht / pdflatex / lualatex)
    Native    // Forces built-in C++ LaTeX-to-HTML converter
};

struct Config {
    std::filesystem::path viewsDir = "views";
    std::filesystem::path outputDir = "_site";
    std::filesystem::path templatesDir = "templates";
    std::filesystem::path assetsDir = "assets";

    std::string siteTitle = "Base de Conocimiento";
    std::string rootBreadcrumbName = "Inicio";
    std::string language = "es";

    LatexMode latexMode = LatexMode::Auto;
    std::string latexCommand = "auto"; // "auto", "make4ht", "pdflatex", "lualatex", "xelatex"

    bool customHomeEnabled = false;
    std::filesystem::path customHomeFile = "templates/home.html";

    bool cleanOutputBeforeBuild = false;
    bool verbose = false;
};

} // namespace wikib::core
