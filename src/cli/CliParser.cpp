#include "wikib/cli/CliParser.hpp"

#include "wikib/core/ConfigLoader.hpp"
#include "wikib/core/Logger.hpp"

#include <iostream>
#include <string>
#include <vector>

namespace wikib::cli {

void CliParser::printUsage(const std::string& programName) {
    std::cout
        << "WikiB - Generador modular de wikis estáticas en C++20\n\n"
        << "Uso:\n"
        << "  " << programName << " [opciones]\n\n"
        << "Opciones:\n"
        << "  -c, --config <ruta>       Archivo de configuración (por defecto: wikib.conf)\n"
        << "  -i, --views <ruta>        Carpeta de vistas (.md, .html, .tex, .txt)\n"
        << "  -o, --output <ruta>       Carpeta de salida (por defecto: _site)\n"
        << "  -t, --templates <ruta>    Carpeta de plantillas HTML\n"
        << "  -a, --assets <ruta>       Carpeta de assets estáticos\n"
        << "      --latex-mode <modo>   Modo LaTeX: auto | system | native\n"
        << "      --latex-cmd <cmd>     Motor LaTeX del SO: auto | make4ht | pdflatex | lualatex | xelatex\n"
        << "      --custom-home <ruta>  Activa una página de inicio personalizada (.html o .md)\n"
        << "      --clean               Limpia la carpeta de salida antes de compilar\n"
        << "  -v, --verbose             Muestra trazas detalladas\n"
        << "  -h, --help                Muestra esta ayuda\n";
}

CliResult CliParser::parse(int argc, char* argv[]) {
    CliResult result;
    const std::string programName = (argc > 0 && argv[0]) ? argv[0] : "wikib";

    std::filesystem::path configPath = "wikib.conf";
    bool explicitConfig = false;

    std::vector<std::string> args;
    for (int i = 1; i < argc; ++i) {
        args.emplace_back(argv[i]);
    }

    // Pre-scan for --help and --config so config file is loaded before CLI overrides
    for (std::size_t i = 0; i < args.size(); ++i) {
        if (args[i] == "-h" || args[i] == "--help") {
            printUsage(programName);
            result.shouldExit = true;
            result.exitCode = 0;
            return result;
        }
        if ((args[i] == "-c" || args[i] == "--config") && i + 1 < args.size()) {
            configPath = args[++i];
            explicitConfig = true;
        }
    }

    if (!core::ConfigLoader::loadFromFile(configPath, result.config, explicitConfig)) {
        result.shouldExit = true;
        result.exitCode = 1;
        return result;
    }

    // Apply CLI overrides
    for (std::size_t i = 0; i < args.size(); ++i) {
        const std::string& arg = args[i];
        auto requireValue = [&](const std::string& flag) -> std::string {
            if (i + 1 >= args.size()) {
                core::Logger::error("Falta valor para la opción: " + flag);
                result.shouldExit = true;
                result.exitCode = 1;
                return {};
            }
            return args[++i];
        };

        if (arg == "-c" || arg == "--config") {
            ++i;
        } else if (arg == "-i" || arg == "--views" || arg == "--input") {
            result.config.viewsDir = requireValue(arg);
        } else if (arg == "-o" || arg == "--output") {
            result.config.outputDir = requireValue(arg);
        } else if (arg == "-t" || arg == "--templates") {
            result.config.templatesDir = requireValue(arg);
        } else if (arg == "-a" || arg == "--assets") {
            result.config.assetsDir = requireValue(arg);
        } else if (arg == "--latex-mode") {
            result.config.latexMode = core::ConfigLoader::parseLatexMode(requireValue(arg));
        } else if (arg == "--latex-cmd") {
            result.config.latexCommand = requireValue(arg);
        } else if (arg == "--custom-home") {
            result.config.customHomeEnabled = true;
            result.config.customHomeFile = requireValue(arg);
        } else if (arg == "--clean") {
            result.config.cleanOutputBeforeBuild = true;
        } else if (arg == "-v" || arg == "--verbose") {
            result.config.verbose = true;
        } else {
            core::Logger::error("Opción desconocida: " + arg);
            printUsage(programName);
            result.shouldExit = true;
            result.exitCode = 1;
            return result;
        }

        if (result.shouldExit) {
            return result;
        }
    }

    core::Logger::setVerbose(result.config.verbose);
    return result;
}

} // namespace wikib::cli
