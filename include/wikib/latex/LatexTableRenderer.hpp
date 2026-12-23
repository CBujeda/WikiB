#pragma once

/**
 * @file LatexTableRenderer.hpp
 * @brief Conversor de entornos `tabular`, `tabular*` y `tabularx` a tablas HTML.
 */

#include <cstddef>
#include <functional>
#include <string>
#include <string_view>

namespace wikib::latex {

/**
 * @brief Renderiza tablas LaTeX (incluyendo `booktabs` y `\multicolumn`) a HTML semántico.
 */
class LatexTableRenderer {
public:
    /// Función de conversión para el contenido inline dentro de cada celda.
    using InlineRenderer = std::function<std::string(std::string_view)>;

    /// Detecta si una línea recortada inicia un entorno `tabular`, `tabular*` o `tabularx`.
    static bool startsWithTabularBegin(std::string_view trimmed,
                                       std::string_view& outEndTag,
                                       bool& outHasWidthArg,
                                       std::size_t& outBeginLen);

    /**
     * @brief Convierte el cuerpo posterior a `\begin{tabular...}` en un bloque `<table>...</table>`.
     * @param rawAfterBegin Contenido entre el final de `\begin{tabular...}` y `\end{tabular...}`.
     * @param hasWidthArg `true` para `tabular*` y `tabularx` (toman un argumento obligatorio `{ancho}`).
     * @param renderInline Callback usado para transformar el contenido inline de cada celda.
     */
    static std::string render(std::string_view rawAfterBegin,
                              bool hasWidthArg,
                              const InlineRenderer& renderInline);
};

} // namespace wikib::latex
