#include "wikib/cli/CliParser.hpp"
#include "wikib/generator/SiteGenerator.hpp"

int main(int argc, char* argv[]) {
    const auto cli = wikib::cli::CliParser::parse(argc, argv);
    if (cli.shouldExit) {
        return cli.exitCode;
    }

    const wikib::generator::SiteGenerator generator(cli.config);
    const auto stats = generator.build();
    return stats.success ? 0 : 1;
}
