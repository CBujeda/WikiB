#include "wikib/core/ConfigLoader.hpp"

#include "wikib/core/Logger.hpp"
#include "wikib/core/PathUtils.hpp"

#include <fstream>
#include <sstream>

namespace wikib::core {

namespace {

bool parseBool(const std::string& raw) {
    const std::string lower = PathUtils::toLower(PathUtils::trim(raw));
    return lower == "true" || lower == "1" || lower == "yes" || lower == "on";
}

std::string stripQuotes(std::string_view value) {
    std::string trimmed = PathUtils::trim(value);
    if (trimmed.size() >= 2 &&
        ((trimmed.front() == '"' && trimmed.back() == '"') ||
         (trimmed.front() == '\'' && trimmed.back() == '\''))) {
        return trimmed.substr(1, trimmed.size() - 2);
    }
    return trimmed;
}

} // namespace

LatexMode ConfigLoader::parseLatexMode(const std::string& value) {
    const std::string lower = PathUtils::toLower(PathUtils::trim(value));
    if (lower == "system") {
        return LatexMode::System;
    }
    if (lower == "native") {
        return LatexMode::Native;
    }
    return LatexMode::Auto;
}

bool ConfigLoader::writeDefaultConfig(const std::filesystem::path& filePath) {
    static constexpr const char* kDefaultConfigContent =
        "# Configuración de WikiB\n"
        "# Las rutas pueden ser relativas al directorio de ejecución o absolutas.\n\n"
        "views_dir = views\n"
        "output_dir = _site\n"
        "templates_dir = templates\n"
        "assets_dir = assets\n\n"
        "site_title = Base de Conocimiento\n"
        "root_breadcrumb_name = Inicio\n"
        "language = es\n\n"
        "# Página de inicio personalizada (opcional)\n"
        "# Si custom_home_enabled = true, se usa custom_home_file como portada (/index.html).\n"
        "# Puede ser un fragmento HTML/Markdown (admite {{children_list}}) o un HTML completo.\n"
        "custom_home_enabled = false\n"
        "custom_home_file = templates/home.html\n\n"
        "# Modo LaTeX: auto | system | native\n"
        "latex_mode = auto\n\n"
        "# Comando LaTeX preferido: auto | make4ht | htlatex | pdflatex | lualatex | xelatex\n"
        "latex_command = auto\n\n"
        "# Limpiar la carpeta output_dir antes de cada compilación\n"
        "clean_output = true\n"
        "verbose = false\n";

    return PathUtils::writeFile(filePath, kDefaultConfigContent);
}

bool ConfigLoader::loadFromFile(const std::filesystem::path& filePath, Config& config, bool required) {
    if (!std::filesystem::exists(filePath)) {
        if (required) {
            Logger::error("Archivo de configuración no encontrado: " + filePath.string());
            return false;
        }
        if (writeDefaultConfig(filePath)) {
            Logger::info("Archivo de configuración creado con valores por defecto: " + filePath.string());
        } else {
            Logger::warn("No se pudo crear el archivo de configuración por defecto: " + filePath.string());
        }
        return true;
    }

    std::ifstream in(filePath);
    if (!in.is_open()) {
        Logger::error("No se pudo abrir el archivo de configuración: " + filePath.string());
        return false;
    }

    std::string line;
    std::size_t lineNumber = 0;
    while (std::getline(in, line)) {
        ++lineNumber;
        std::string trimmed = PathUtils::trim(line);
        if (trimmed.empty() || trimmed[0] == '#' || trimmed[0] == ';' || trimmed[0] == '[') {
            continue;
        }

        const auto eqPos = trimmed.find('=');
        if (eqPos == std::string::npos) {
            Logger::warn("Línea ignorada en " + filePath.string() + ":" + std::to_string(lineNumber));
            continue;
        }

        const std::string key = PathUtils::toLower(PathUtils::trim(trimmed.substr(0, eqPos)));
        const std::string value = stripQuotes(trimmed.substr(eqPos + 1));

        if (key == "views_dir" || key == "input_dir") {
            config.viewsDir = value;
        } else if (key == "output_dir" || key == "site_dir") {
            config.outputDir = value;
        } else if (key == "templates_dir") {
            config.templatesDir = value;
        } else if (key == "assets_dir") {
            config.assetsDir = value;
        } else if (key == "site_title") {
            config.siteTitle = value;
        } else if (key == "root_breadcrumb_name") {
            config.rootBreadcrumbName = value;
        } else if (key == "language") {
            config.language = value;
        } else if (key == "latex_mode") {
            config.latexMode = parseLatexMode(value);
        } else if (key == "latex_command") {
            config.latexCommand = value;
        } else if (key == "custom_home_enabled") {
            config.customHomeEnabled = parseBool(value);
        } else if (key == "custom_home_file") {
            config.customHomeFile = value;
        } else if (key == "clean_output") {
            config.cleanOutputBeforeBuild = parseBool(value);
        } else if (key == "verbose") {
            config.verbose = parseBool(value);
        } else {
            Logger::warn("Clave de configuración desconocida: '" + key + "' en " + filePath.string());
        }
    }

    return true;
}

} // namespace wikib::core
