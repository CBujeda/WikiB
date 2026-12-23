#include "wikib/core/ConfigLoader.hpp"
#include "wikib/core/NaturalSort.hpp"
#include "wikib/core/PathUtils.hpp"
#include "wikib/generator/SiteGenerator.hpp"
#include "wikib/latex/LatexDependencyScanner.hpp"
#include "wikib/latex/LatexTextUtils.hpp"
#include "wikib/latex/NativeLatexConverter.hpp"
#include "wikib/latex/SystemLatexCompiler.hpp"
#include "wikib/parser/FrontmatterParser.hpp"
#include "wikib/parser/HtmlParser.hpp"
#include "wikib/parser/MarkdownParser.hpp"

#include <cassert>
#include <filesystem>
#include <iostream>

namespace fs = std::filesystem;

namespace {

void testPathUtilsAndNaturalSort() {
    assert(wikib::core::PathUtils::cleanDisplayName("02-variables-y-tipos.html") == "Variables Y Tipos");
    assert(wikib::core::PathUtils::cleanDisplayName("01_introduccion") == "Introduccion");
    assert(wikib::core::PathUtils::escapeHtml("<a & \"b\">") == "&lt;a &amp; &quot;b&quot;&gt;");
    assert(wikib::core::naturalLess("02-tema", "10-tema"));
    assert(!wikib::core::naturalLess("10-tema", "02-tema"));
}

void testFrontmatter() {
    const std::string doc =
        "---\n"
        "title: \"1.1 Introducción\"\n"
        "order: 3\n"
        "tags: [cpp, sistemas]\n"
        "---\n"
        "# Hola\n";

    auto [meta, body] = wikib::parser::FrontmatterParser::extract(doc);
    assert(meta.title == "1.1 Introducción");
    assert(meta.order.has_value() && *meta.order == 3);
    assert(meta.tags.size() == 2 && meta.tags[0] == "cpp");
    assert(body == "# Hola\n");
}

void testMarkdownParser() {
    const std::string md =
        "# Título\n\n"
        "Texto con **negrita**, *cursiva*, `código` y fórmula $O(n \\log n)$.\n\n"
        "- Uno\n"
        "- Dos\n\n"
        "```cpp\n"
        "int x = 1 < 2;\n"
        "```\n\n"
        "<div class=\"callout\">\n"
        "  <p>Bloque HTML embebido</p>\n"
        "</div>\n";

    const std::string html = wikib::parser::MarkdownParser::convertToHtml(md);
    assert(html.find("<h1>Título</h1>") != std::string::npos);
    assert(html.find("<strong>negrita</strong>") != std::string::npos);
    assert(html.find("<em>cursiva</em>") != std::string::npos);
    assert(html.find("<code>código</code>") != std::string::npos);
    assert(html.find("$O(n \\log n)$") != std::string::npos);
    assert(html.find("<li>Uno</li>") != std::string::npos);
    assert(html.find("int x = 1 &lt; 2;") != std::string::npos);
    assert(html.find("<div class=\"callout\">") != std::string::npos);
}

void testConfigLoader() {
    const fs::path tmpConf = fs::temp_directory_path() / "wikib_test_config.conf";
    wikib::core::PathUtils::writeFile(
        tmpConf,
        "views_dir = custom_views\n"
        "output_dir = custom_site\n"
        "latex_mode = native\n"
        "clean_output = true\n");

    wikib::core::Config cfg;
    assert(wikib::core::ConfigLoader::loadFromFile(tmpConf, cfg, true));
    assert(cfg.viewsDir == "custom_views");
    assert(cfg.outputDir == "custom_site");
    assert(cfg.latexMode == wikib::core::LatexMode::Native);
    assert(cfg.cleanOutputBeforeBuild == true);

    std::error_code ec;
    fs::remove(tmpConf, ec);
}

void testEndToEndWithLatexProjectAndTxt() {
    const fs::path root = fs::temp_directory_path() / "wikib_e2e_test";
    std::error_code ec;
    fs::remove_all(root, ec);

    const fs::path views = root / "views";
    const fs::path out = root / "_site";

    // Create sample .md, .txt, and a multi-file .tex project with subfolders
    wikib::core::PathUtils::writeFile(views / "01-intro.md", "---\ntitle: Intro\n---\nHola **mundo**.\n");
    wikib::core::PathUtils::writeFile(views / "02-notas.txt", "Linea 1 <raw>\nLinea 2\n");
    wikib::core::PathUtils::writeFile(
        views / "latex-demo" / "main.tex",
        "\\documentclass{article}\n"
        "\\title{Apuntes de Prueba}\n"
        "\\begin{document}\n"
        "\\maketitle\n"
        "\\input{secciones/sec1}\n"
        "\\end{document}\n");
    wikib::core::PathUtils::writeFile(
        views / "latex-demo" / "secciones" / "sec1.tex",
        "\\section{Primera Sección}\n"
        "Contenido con fórmula $E = mc^2$.\n");

    // Verify LatexDependencyScanner detects sec1.tex as subfile and secciones/ as internal dir
    const auto texScan = wikib::latex::LatexDependencyScanner::scan(views);
    assert(texScan.isSubTexFile(views / "latex-demo" / "secciones" / "sec1.tex"));
    assert(texScan.isInternalLatexDir(views / "latex-demo" / "secciones"));

    // Run SiteGenerator in native LaTeX mode for deterministic fast unit testing
    wikib::core::Config cfg;
    cfg.viewsDir = views;
    cfg.outputDir = out;
    cfg.templatesDir = root / "missing_templates"; // exercises built-in fallback templates
    cfg.assetsDir = root / "missing_assets";
    cfg.latexMode = wikib::core::LatexMode::Native;
    cfg.cleanOutputBeforeBuild = true;

    const wikib::generator::SiteGenerator generator(cfg);
    const auto stats = generator.build();
    assert(stats.success);
    assert(stats.documentsGenerated == 3); // 01-intro.md, 02-notas.txt, latex-demo/main.tex (NOT sec1.tex!)
    assert(stats.directoriesGenerated == 2); // root + latex-demo (NOT secciones/!)

    assert(fs::exists(out / "index.html"));
    assert(fs::exists(out / "01-intro.html"));
    assert(fs::exists(out / "02-notas.html"));
    assert(fs::exists(out / "latex-demo" / "index.html"));
    assert(fs::exists(out / "latex-demo" / "main.html"));
    assert(!fs::exists(out / "latex-demo" / "secciones" / "index.html"));
    assert(!fs::exists(out / "latex-demo" / "secciones" / "sec1.html"));

    const std::string txtHtml = wikib::core::PathUtils::readFile(out / "02-notas.html");
    assert(txtHtml.find("<pre class=\"plain-text\">Linea 1 &lt;raw&gt;") != std::string::npos);

    const std::string texHtml = wikib::core::PathUtils::readFile(out / "latex-demo" / "main.html");
    assert(texHtml.find("Apuntes de Prueba") != std::string::npos);
    assert(texHtml.find("<h2>Primera Sección</h2>") != std::string::npos);
    assert(texHtml.find("$E = mc^2$") != std::string::npos);

    fs::remove_all(root, ec);
}

void testAutoCreateConfigAndDirsAndCustomHome() {
    const fs::path root = fs::temp_directory_path() / "wikib_autocreate_test";
    std::error_code ec;
    fs::remove_all(root, ec);

    // 1. Missing config file is auto-created with defaults
    const fs::path missingConf = root / "wikib.conf";
    wikib::core::Config cfg;
    assert(wikib::core::ConfigLoader::loadFromFile(missingConf, cfg, false));
    assert(fs::exists(missingConf));

    // 2. Missing views/ and _site/ directories are auto-created during build
    cfg.viewsDir = root / "views";
    cfg.outputDir = root / "_site";
    cfg.templatesDir = root / "missing_templates";
    cfg.assetsDir = root / "missing_assets";

    // 3. Custom home page fragment with {{children_list}}
    const fs::path customHome = root / "custom_home.html";
    wikib::core::PathUtils::writeFile(
        customHome,
        "---\ntitle: \"Mi Portada Custom\"\n---\n<p>Hola portada</p>\n{{children_list}}\n");
    cfg.customHomeEnabled = true;
    cfg.customHomeFile = customHome;

    const wikib::generator::SiteGenerator generator(cfg);
    const auto stats = generator.build();
    assert(stats.success);
    assert(fs::exists(cfg.viewsDir));
    assert(fs::exists(cfg.outputDir));
    assert(fs::exists(cfg.outputDir / "index.html"));

    const std::string homeHtml = wikib::core::PathUtils::readFile(cfg.outputDir / "index.html");
    assert(homeHtml.find("Mi Portada Custom") != std::string::npos);
    assert(homeHtml.find("<p>Hola portada</p>") != std::string::npos);

    fs::remove_all(root, ec);
}

void testSystemLatexEngineDetection() {
    using wikib::latex::LatexTextUtils;
    using wikib::latex::SystemLatexCompiler;

    const auto luaMagic = SystemLatexCompiler::detectRequiredTexEngineFromSource(
        "% !TEX program = lualatex\n\\documentclass{article}\n");
    assert(luaMagic.has_value() && *luaMagic == "lualatex");

    const auto xeMagic = SystemLatexCompiler::detectRequiredTexEngineFromSource(
        "% !TEX TS-program = xelatex\n\\documentclass{article}\n");
    assert(xeMagic.has_value() && *xeMagic == "xelatex");

    const auto pdfMagic = SystemLatexCompiler::detectRequiredTexEngineFromSource(
        "% !TEX program = pdflatex\n\\documentclass{article}\n");
    assert(pdfMagic.has_value() && *pdfMagic == "pdflatex");

    const auto luaPkg = SystemLatexCompiler::detectRequiredTexEngineFromSource(
        "\\documentclass{article}\n\\usepackage{luatexja}\n");
    assert(luaPkg.has_value() && *luaPkg == "lualatex");

    const auto xePkg = SystemLatexCompiler::detectRequiredTexEngineFromSource(
        "\\documentclass{article}\n\\usepackage{xeCJK}\n");
    assert(xePkg.has_value() && *xePkg == "xelatex");

    const auto uniPkg = SystemLatexCompiler::detectRequiredTexEngineFromSource(
        "\\documentclass{article}\n\\usepackage{fontspec}\n");
    assert(uniPkg.has_value() && *uniPkg == "unicode");

    const auto commented = SystemLatexCompiler::detectRequiredTexEngineFromSource(
        "\\documentclass{article}\n% \\usepackage{fontspec}\n");
    assert(!commented.has_value());

    const auto basic = SystemLatexCompiler::detectRequiredTexEngineFromSource(
        "\\documentclass{article}\n\\begin{document}Hola\\end{document}\n");
    assert(!basic.has_value());

    const auto includes = LatexTextUtils::extractIncludeTargets(
        "\\input{secciones/intro}\n\\includegraphics{fig.png}\n\\include{cap2}\n\\subfile{anexo}");
    assert(includes.size() == 3);
    assert(includes[0] == "secciones/intro");
    assert(includes[1] == "cap2");
    assert(includes[2] == "anexo");
}

void testNativeLatexConverterAdvanced() {
    const std::string tex =
        "\\documentclass{article}\n"
        "\\title{Módulo 0 — Lección 1\\\\El sistema}\n"
        "\\begin{document}\n"
        "\\maketitle\n"
        "\\section{Vocales largas (\\emph{chōon})}\n"
        "\\textbf{Por qué el \\emph{rōmaji} y \\emph{kana}:}\n\n"
        "\\begin{quote}\n"
        "Cita de prueba con ``comillas''.\n"
        "\\end{quote}\n\n"
        "\\begin{center}\n"
        "\\begin{tabular}{@{}lccp{6.4cm}@{}}\n"
        "  \\toprule\n"
        "  \\textbf{Sistema} & \\textbf{Ejemplo} & \\textbf{Regla} & \\textbf{Notas} \\\\\n"
        "  \\midrule\n"
        "  Hiragana & あ / の & $a \\rightarrow b$ & Palabras nativas \\\\\n"
        "  Nasal & \\multicolumn{3}{c}{ん (\\emph{n})} \\\\\n"
        "  \\bottomrule\n"
        "\\end{tabular}\n"
        "\\end{center}\n\n"
        "\\begin{tabular}{@{}lccccc@{}}\n"
        "  \\toprule\n"
        "  \\textbf{Fila} & \\textbf{a} & \\textbf{i} & \\textbf{u} & \\textbf{e} & \\textbf{o} \\\\\n"
        "  \\midrule\n"
        "  Nasal & \\multicolumn{5}{c}{ん (\\emph{n})} \\\\\n"
        "  \\bottomrule\n"
        "\\end{tabular}\n\n"
        "\\begin{itemize}\n"
        "  \\item Externo:\n"
        "    \\begin{itemize}\n"
        "      \\item Interno 1\n"
        "      \\item Interno 2\n"
        "    \\end{itemize}\n"
        "  \\item Segundo externo\n"
        "\\end{itemize}\n"
        "\\end{document}\n";

    const auto parsed = wikib::latex::NativeLatexConverter::convertSource(tex);
    assert(parsed.metadata.title == "Módulo 0 — Lección 1 El sistema");
    assert(parsed.htmlBody.find("<h2>Vocales largas (<em>chōon</em>)</h2>") != std::string::npos);
    assert(parsed.htmlBody.find("<strong>Por qué el <em>rōmaji</em> y <em>kana</em>:</strong>") != std::string::npos);
    assert(parsed.htmlBody.find("<blockquote>") != std::string::npos);
    assert(parsed.htmlBody.find("</blockquote>") != std::string::npos);
    assert(parsed.htmlBody.find("\\begin{quote}") == std::string::npos);
    assert(parsed.htmlBody.find("<table>") != std::string::npos);
    assert(parsed.htmlBody.find("<thead>") != std::string::npos);
    assert(parsed.htmlBody.find("<th>") != std::string::npos);
    assert(parsed.htmlBody.find("<tbody>") != std::string::npos);
    assert(parsed.htmlBody.find("<td>") != std::string::npos);
    assert(parsed.htmlBody.find("<td colspan=\"5\">ん (<em>n</em>)</td>") != std::string::npos);
    assert(parsed.htmlBody.find("$a \\rightarrow b$") != std::string::npos);
    assert(parsed.htmlBody.find("あ / の") != std::string::npos);
    assert(parsed.htmlBody.find("\\begin{tabular}") == std::string::npos);
    assert(parsed.htmlBody.find("\\toprule") == std::string::npos);

    std::size_t ulOpen = 0;
    std::size_t ulClose = 0;
    std::size_t pos = 0;
    while ((pos = parsed.htmlBody.find("<ul>", pos)) != std::string::npos) {
        ++ulOpen;
        pos += 4;
    }
    pos = 0;
    while ((pos = parsed.htmlBody.find("</ul>", pos)) != std::string::npos) {
        ++ulClose;
        pos += 5;
    }
    assert(ulOpen == 2 && ulClose == 2);
}

void testLargeHtmlBodyExtractionNoStackOverflow() {
    std::string bodyInner;
    bodyInner.reserve(170000);
    for (int i = 0; i < 4000; ++i) {
        bodyInner += "<p>Fila de prueba con Hiragana あいうえお y Katakana アイウエオ.</p>\n";
    }
    const std::string html =
        "<!DOCTYPE html>\n<html><head><TITLE>Prueba Grande</TITLE></head>"
        "<BODY class=\"main\">" + bodyInner + "</BODY></html>\n";

    const auto titleOpt = wikib::core::PathUtils::extractHtmlTagContent(html, "title");
    assert(titleOpt.has_value() && *titleOpt == "Prueba Grande");

    const auto bodyOpt = wikib::core::PathUtils::extractHtmlTagContent(html, "body");
    assert(bodyOpt.has_value() && *bodyOpt == bodyInner);

    // También comprobar HtmlParser de extremo a extremo sobre un archivo temporal grande
    const fs::path tmpHtml = fs::temp_directory_path() / "wikib_large_html_test.html";
    assert(wikib::core::PathUtils::writeFile(tmpHtml, html));

    wikib::core::Config cfg;
    const wikib::parser::HtmlParser htmlParser;
    const auto parsed = htmlParser.parse(tmpHtml, "large.html", cfg);
    assert(parsed.metadata.title == "Prueba Grande");
    assert(parsed.htmlBody.size() == bodyInner.size());

    std::error_code ec;
    fs::remove(tmpHtml, ec);
}

void testPdfDocumentsAndLatexInteraction() {
    assert(wikib::core::PathUtils::cleanDisplayName("01_hojas_practica_kana.pdf") == "Hojas Practica Kana");

    const fs::path root = fs::temp_directory_path() / "wikib_pdf_test";
    std::error_code ec;
    fs::remove_all(root, ec);

    const fs::path views = root / "views";
    const fs::path out = root / "_site";
    const fs::path modulo = views / "modulo";

    // Archivo .tex raíz que referencia una figura PDF
    wikib::core::PathUtils::writeFile(
        modulo / "01_tema.tex",
        "\\documentclass{article}\n"
        "\\title{Tema Uno}\n"
        "\\begin{document}\n"
        "\\includegraphics[width=0.5\\textwidth]{figuras/diagrama.pdf}\n"
        "\\end{document}\n");
    // PDF hermano de 01_tema.tex (debe ignorarse para evitar colisión)
    wikib::core::PathUtils::writeFile(modulo / "01_tema.pdf", "%PDF-1.4 sibling");
    // Figura PDF referenciada por \includegraphics (figuras/ debe seguir siendo carpeta interna)
    wikib::core::PathUtils::writeFile(modulo / "figuras" / "diagrama.pdf", "%PDF-1.4 figure");
    // PDFs independientes navegables en 06 Ejercicios/ y soluciones/
    wikib::core::PathUtils::writeFile(modulo / "06 Ejercicios" / "01_ficha.pdf", "%PDF-1.4 worksheet");
    wikib::core::PathUtils::writeFile(modulo / "06 Ejercicios" / "soluciones" / "01_solucion.pdf", "%PDF-1.4 solution");

    const auto scan = wikib::latex::LatexDependencyScanner::scan(views);
    assert(scan.isInternalLatexDir(modulo / "figuras"));
    assert(!scan.isInternalLatexDir(modulo / "06 Ejercicios"));
    assert(!scan.isInternalLatexDir(modulo / "06 Ejercicios" / "soluciones"));
    assert(scan.isSiblingLatexPdf(modulo / "01_tema.pdf"));
    assert(scan.isReferencedLatexAsset(modulo / "figuras" / "diagrama.pdf"));

    wikib::core::Config cfg;
    cfg.viewsDir = views;
    cfg.outputDir = out;
    cfg.templatesDir = root / "missing_templates";
    cfg.assetsDir = root / "missing_assets";
    cfg.latexMode = wikib::core::LatexMode::Native;
    cfg.cleanOutputBeforeBuild = true;

    const wikib::generator::SiteGenerator generator(cfg);
    const auto stats = generator.build();
    assert(stats.success);

    // 06 Ejercicios/ y soluciones/ deben aparecer con sus páginas HTML y PDFs copiados
    assert(fs::exists(out / "modulo" / "06 Ejercicios" / "index.html"));
    assert(fs::exists(out / "modulo" / "06 Ejercicios" / "01_ficha.html"));
    assert(fs::exists(out / "modulo" / "06 Ejercicios" / "01_ficha.pdf"));
    assert(fs::exists(out / "modulo" / "06 Ejercicios" / "soluciones" / "index.html"));
    assert(fs::exists(out / "modulo" / "06 Ejercicios" / "soluciones" / "01_solucion.html"));
    assert(fs::exists(out / "modulo" / "06 Ejercicios" / "soluciones" / "01_solucion.pdf"));

    const std::string moduloIndex = wikib::core::PathUtils::readFile(out / "modulo" / "index.html");
    assert(moduloIndex.find("06 Ejercicios/") != std::string::npos);

    const std::string fichaHtml = wikib::core::PathUtils::readFile(out / "modulo" / "06 Ejercicios" / "01_ficha.html");
    assert(fichaHtml.find("<iframe src=\"/modulo/06 Ejercicios/01_ficha.pdf\"") != std::string::npos);
    assert(fichaHtml.find("Descargar PDF") != std::string::npos);

    // figuras/ debe seguir sin índice ni página HTML propia, pero con diagrama.pdf copiado
    assert(!fs::exists(out / "modulo" / "figuras" / "index.html"));
    assert(!fs::exists(out / "modulo" / "figuras" / "diagrama.html"));
    assert(fs::exists(out / "modulo" / "figuras" / "diagrama.pdf"));

    fs::remove_all(root, ec);
}

} // namespace

int main() {
    testPathUtilsAndNaturalSort();
    testFrontmatter();
    testMarkdownParser();
    testConfigLoader();
    testEndToEndWithLatexProjectAndTxt();
    testAutoCreateConfigAndDirsAndCustomHome();
    testSystemLatexEngineDetection();
    testNativeLatexConverterAdvanced();
    testLargeHtmlBodyExtractionNoStackOverflow();
    testPdfDocumentsAndLatexInteraction();
    std::cout << "Todos los tests unitarios de WikiB pasaron correctamente.\n";
    return 0;
}
