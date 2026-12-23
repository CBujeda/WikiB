#pragma once

/**
 * @file PdfViewerRenderer.hpp
 * @brief Generación compartida del HTML del visor de PDF y su barra de herramientas.
 */

#include <string>

namespace wikib::pdf {

/**
 * @brief Opciones de presentación para el visor PDF incrustado.
 */
struct PdfViewerOptions {
    /// URL web del archivo PDF (por ejemplo `/Idiomas/.../ficha.pdf`).
    std::string pdfWebUrl;

    /// Título legible del documento (se escapa para HTML antes de incrustarlo).
    std::string title;

    /// URL opcional para volver a la versión HTML (por ejemplo en páginas LaTeX `<stem>-pdf.html`).
    std::string backHtmlUrl;

    /// Altura del `<iframe>` en píxeles.
    int heightPx = 820;
};

/**
 * @brief Renderiza el visor PDF incrustado y las barras de acceso reutilizadas por `PdfParser` y `wikib::latex`.
 */
class PdfViewerRenderer {
public:
    /// Genera el HTML completo del visor (`<div class="latex-pdf-toolbar">` + `<div class="latex-pdf-viewer">`).
    static std::string renderViewer(const PdfViewerOptions& options);

    /// Genera la barra superior usada por las páginas HTML de LaTeX para acceder o descargar su PDF acompañante.
    static std::string renderHtmlHeaderToolbar(const std::string& pdfPageWebUrl,
                                               const std::string& pdfWebUrl);
};

} // namespace wikib::pdf
