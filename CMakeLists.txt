cmake_minimum_required(VERSION 3.20)
project(WikiB VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_library(wikib_lib STATIC
    src/core/ConfigLoader.cpp
    src/core/Logger.cpp
    src/core/NaturalSort.cpp
    src/core/PathUtils.cpp
    src/model/SiteTree.cpp
    src/scanner/ContentScanner.cpp
    src/pdf/PdfViewerRenderer.cpp
    src/pdf/PdfParser.cpp
    src/latex/LatexTextUtils.cpp
    src/latex/LatexIncludeResolver.cpp
    src/latex/LatexDependencyScanner.cpp
    src/latex/LatexTableRenderer.cpp
    src/latex/NativeLatexConverter.cpp
    src/latex/SystemLatexCompiler.cpp
    src/latex/LatexParser.cpp
    src/parser/ParserRegistry.cpp
    src/parser/FrontmatterParser.cpp
    src/parser/MarkdownParser.cpp
    src/parser/HtmlParser.cpp
    src/parser/TextParser.cpp
    src/navigation/BreadcrumbBuilder.cpp
    src/navigation/SidebarBuilder.cpp
    src/navigation/SequenceBuilder.cpp
    src/render/TemplateEngine.cpp
    src/render/IndexRenderer.cpp
    src/render/PageRenderer.cpp
    src/generator/AssetCopier.cpp
    src/generator/SiteGenerator.cpp
    src/cli/CliParser.cpp
)

target_include_directories(wikib_lib PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/include
)

if (MSVC)
    target_compile_options(wikib_lib PRIVATE /W4)
else()
    target_compile_options(wikib_lib PRIVATE -Wall -Wextra -Wpedantic)
endif()

add_executable(wikib src/main.cpp)
target_link_libraries(wikib PRIVATE wikib_lib)

enable_testing()
add_executable(wikib_tests tests/test_wikib.cpp)
target_link_libraries(wikib_tests PRIVATE wikib_lib)
add_test(NAME wikib_unit_tests COMMAND wikib_tests)
