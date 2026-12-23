# Subsistema PDF de WikiB (`wikib::pdf`)

Este módulo encapsula la presentación y el parseo de documentos `.pdf` independientes dentro de WikiB, y ofrece un renderizador compartido para que `wikib::latex` no duplique el HTML del visor.

## Arquitectura y dependencias

- **`wikib::pdf`** solo depende de `core`, `model` y `parser` (`IParser`, `ParsedContent`). No conoce nada sobre LaTeX.
- **`wikib::latex`** (`SystemLatexCompiler`) reutiliza `pdf::PdfViewerRenderer`, manteniendo un grafo de dependencias acíclico (`latex` → `pdf`).

| Archivo | Responsabilidad |
| --- | --- |
| `PdfViewerRenderer.{hpp,cpp}` | Genera el HTML del visor (`<iframe>`, botones *Abrir PDF*, *Descargar PDF* y enlace opcional *Volver a versión HTML*) y la barra de acceso rápido al PDF para páginas HTML de LaTeX. |
| `PdfParser.{hpp,cpp}` | Implementa `parser::IParser` para `DocumentFormat::Pdf`. No realiza escrituras en disco: devuelve el HTML del visor y declara el `.pdf` original en `ParsedContent::companionFiles`. |

## Relación con `AssetCopier` y `ContentScanner`

1. **`ContentScanner`** detecta archivos `.pdf` como `DocumentFormat::Pdf`, salvo:
   - `_index.pdf` / `index.pdf` (no se usan como cabecera de carpeta).
   - PDFs hermanos de un `.tex` raíz (`tema.tex` + `tema.pdf`).
   - PDFs referenciados por `\includegraphics` desde un `.tex` (se copian como recursos estáticos sin generar página).
2. **`ParserRegistry`** delega los nodos `DocumentFormat::Pdf` en **`PdfParser`**.
3. **`generator::AssetCopier`** recorre el árbol de nodos y copia todos los `companionFiles` (incluido el `.pdf` original) junto a su `.html` en el directorio de salida.
