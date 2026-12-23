/**
 * @file PdfParser.cpp
 * @brief Implementación del parser de documentos `.pdf` independientes.
 */

#include "wikib/pdf/PdfParser.hpp"

#include "wikib/core/PathUtils.hpp"
#include "wikib/pdf/PdfViewerRenderer.hpp"

namespace wikib::pdf {

parser::ParsedContent PdfParser::parse(const std::filesystem::path& sourcePath,
                                       const std::filesystem::path& relativeOutputPath,
                                       const core::Config& /*config*/) const {
    std::filesystem::path pdfRelPath = relativeOutputPath;
    pdfRelPath.replace_extension(".pdf");

    const std::string pdfWebUrl = core::PathUtils::toWebUrl(pdfRelPath, false);
    const std::string title = core::PathUtils::cleanDisplayName(sourcePath.stem().string());

    parser::ParsedContent result;
    result.htmlBody = PdfViewerRenderer::renderViewer(PdfViewerOptions{
        pdfWebUrl,
        title,
        "",
        820
    });
    result.companionFiles.push_back(model::CompanionFile{sourcePath, pdfRelPath});
    return result;
}

} // namespace wikib::pdf
