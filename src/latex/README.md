# Subsistema LaTeX de WikiB (`wikib::latex`)

Este módulo agrupa toda la lógica relacionada con el escaneo, la compilación y la conversión de documentos LaTeX (`.tex`) dentro de WikiB.

## Arquitectura y responsabilidad de cada archivo

| Archivo | Responsabilidad |
| --- | --- |
| `LatexTextUtils.{hpp,cpp}` | Utilidades léxicas compartidas (sin `std::regex`): escapes, llaves/corchetes balanceados, limpieza de comentarios, extracción y limpieza de `\title{...}`, detección de motor requerido (`lualatex`/`xelatex`/`pdflatex`), comprobación de múltiples pasadas y extracción iterativa de rutas de inclusión. |
| `LatexIncludeResolver.{hpp,cpp}` | Expande recursivamente `\input{...}`, `\include{...}` y `\subfile{...}` con detección de ciclos. |
| `LatexDependencyScanner.{hpp,cpp}` | Recorre `views/` para distinguir archivos `.tex` raíz (`\documentclass`), subarchivos incluidos y carpetas internas de un proyecto LaTeX (`secciones/`, `figuras/`, etc.). |
| `LatexTableRenderer.{hpp,cpp}` | Convierte entornos `tabular`, `tabular*` y `tabularx` (incluyendo `booktabs` y `\multicolumn`) a HTML semántico (`<table>`, `<thead>`, `<tbody>`, `<th>`, `<td>`). |
| `NativeLatexConverter.{hpp,cpp}` | Conversor puro en C++20 utilizado en modo `native` o como respaldo si falla el motor del sistema. Soporta secciones, formato anidado, matemáticas `$...$`/`$$...$$`, citas, listas anidadas, bloques `verbatim`/`lstlisting` y tablas. |
| `SystemLatexCompiler.{hpp,cpp}` | Ejecuta los motores del sistema (`make4ht`, `htlatex`, `pdflatex`, `lualatex`, `xelatex`), genera el PDF acompañante y la página visor `<stem>-pdf.html`. |
| `LatexParser.{hpp,cpp}` | Implementa `parser::IParser` y coordina `SystemLatexCompiler` y `NativeLatexConverter` según `latex_mode`. |

## Flujo de escaneo y compilación

1. **`ContentScanner`** llama a **`LatexDependencyScanner::scan(viewsDir)`** para identificar qué `.tex` son documentos raíz y qué archivos/subcarpetas son internos.
2. Para cada `.tex` raíz, **`ParserRegistry`** delega en **`LatexParser::parse(...)`**.
3. Según `config.latexMode`:
   - `native`: llama directamente a **`NativeLatexConverter::convertFile(...)`**, que usa **`LatexIncludeResolver`**, **`LatexTextUtils`** y **`LatexTableRenderer`**.
   - `auto` / `system`: llama primero a **`SystemLatexCompiler::compile(...)`**. Si falla o no hay motor instalado, recurre a **`NativeLatexConverter`** como respaldo.

## Detección automática de motor TeX

`LatexTextUtils::detectRequiredEngine` inspecciona:

1. Directivas mágicas en las primeras 20 líneas: `% !TEX program = lualatex|xelatex|pdflatex` (o `TS-program`).
2. Paquetes y primitivas en el código sin comentarios:
   - `luatexja`, `luacode`, `\directlua`, `luatexbase` → `lualatex` (`make4ht -l`).
   - `xeCJK`, `xecjk`, `xltxtra`, `xunicode` → `xelatex` (`make4ht -x`).
   - `fontspec`, `polyglossia`, `unicode-math`, `\setmainfont`, `\setsansfont`, `\setmonofont` → `unicode` (prefiere `lualatex`, luego `xelatex`).

## Extracción segura de `<body>` sin `std::regex`

Las implementaciones de `std::regex` (como la de `libstdc++`) evalúan patrones tipo `<body[^>]*>([\s\S]*?)</body>` mediante recursión DFS en la pila, lo que provoca un desbordamiento de pila (`SIGSEGV`) con documentos HTML grandes (por ejemplo `02_hiragana.html` de ~63 KB generado por `make4ht -l`).

Para evitarlo por completo, **`SystemLatexCompiler`** (y **`HtmlParser`**) extraen `<body>` y `<title>` con `core::PathUtils::extractHtmlTagContent`, que es **iterativa**, insensible a mayúsculas/minúsculas y tiene coste de pila $O(1)$.
