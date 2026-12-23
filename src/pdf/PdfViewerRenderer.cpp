/**
 * @file PdfViewerRenderer.cpp
 * @brief Implementación del renderizador compartido del visor de PDF.
 */

#include "wikib/pdf/PdfViewerRenderer.hpp"

#include "wikib/core/PathUtils.hpp"

#include <sstream>

namespace wikib::pdf {

std::string PdfViewerRenderer::renderViewer(const PdfViewerOptions& options) {
    const std::string safeTitle = core::PathUtils::escapeHtml(options.title);
    const std::string safePdfUrl = core::PathUtils::escapeHtml(options.pdfWebUrl);

    std::ostringstream html;
    html << "<div class=\"latex-pdf-toolbar\">\n";
    if (!options.backHtmlUrl.empty()) {
        html << "  <a class=\"latex-btn\" href=\"" << core::PathUtils::escapeHtml(options.backHtmlUrl)
             << "\">&larr; Volver a versión HTML</a>\n";
    }
    html << "  <a class=\"latex-btn\" href=\"" << safePdfUrl
         << "\" target=\"_blank\" rel=\"noopener\">Abrir PDF en nueva pestaña</a>\n"
         << "  <a class=\"latex-btn\" href=\"" << safePdfUrl << "\" download>Descargar PDF</a>\n"
         << "</div>\n"
         << "<div class=\"latex-pdf-viewer\">\n"
         << "  <iframe src=\"" << safePdfUrl << "\" title=\"" << safeTitle
         << "\" width=\"100%\" height=\"" << options.heightPx
         << "\" style=\"border: 2px solid var(--fg); background: #fff;\"></iframe>\n"
         << "</div>\n";
    return html.str();
}

std::string PdfViewerRenderer::renderHtmlHeaderToolbar(const std::string& pdfPageWebUrl,
                                                       const std::string& pdfWebUrl) {
    std::ostringstream html;
    html << "<div class=\"latex-pdf-toolbar\">\n"
         << "  <a class=\"latex-btn\" href=\"" << core::PathUtils::escapeHtml(pdfPageWebUrl)
         << "\">Ver versión PDF</a>\n"
         << "  <a class=\"latex-btn\" href=\"" << core::PathUtils::escapeHtml(pdfWebUrl)
         << "\" download>Descargar PDF</a>\n"
         << "</div>\n";
    return html.str();
}

} // namespace wikib::pdf
