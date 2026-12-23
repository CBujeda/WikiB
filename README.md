# WikiB

Generador estático de wikis y bases de conocimiento escrito en **C++20** puro, modular y **sin dependencias externas**.

Convierte automáticamente una carpeta de apuntes (`views/`) con archivos **Markdown (`.md`)**, **HTML (`.html`)**, **LaTeX (`.tex` y sus subarchivos/figuras)**, **PDF (`.pdf`)** y **texto plano (`.txt`)** en una web estática completa (`_site/`) con:

- **Índices automáticos por carpeta**: cada directorio `dir/` genera automáticamente `dir/index.html` con el listado ordenado de sus hijos, sin necesidad de crear archivos `index` manualmente.
- **Navegación completa automática**: hilos de Ariadna (*breadcrumbs*), barra lateral contextual (*sidebar*) y enlaces secuenciales *Anterior / Siguiente*.
- **Parser Markdown propio en C++20**: soporta encabezados, listas, tablas GFM, bloques de código, citas, HTML embebido y matemáticas LaTeX (`$...$`, `$$...$$`) listas para KaTeX.
- **Compilación híbrida de LaTeX (`.tex`)**:
  - Usa automáticamente el motor LaTeX del sistema operativo (`make4ht`, `htlatex`, `pdflatex`, `lualatex`, `xelatex`) si está instalado, respetando tus paquetes, diagramas TikZ y subcarpetas (`secciones/`, `figuras/`, etc.) compilando **únicamente el archivo `.tex` raíz**.
  - Si no hay motor LaTeX instalado (o se elige `latex_mode = native`), aplica el conversor nativo en C++ resolviendo `\input` / `\include` / `\subfile`.
- **Soporte nativo de PDF (`.pdf`)**: genera automáticamente una página HTML con visor incrustado y botones de apertura/descarga, copiando el archivo original junto a su página (excluyendo figuras PDF referenciadas por LaTeX y PDFs hermanos de un `.tex` raíz).
- **Soporte de texto plano (`.txt`)**: renderiza archivos de texto escapando HTML en un bloque `<pre class="plain-text">`.
- **Página de inicio personalizada (opcional)**: activable desde `wikib.conf` o mediante CLI.
- **Inicialización automática**: si no existen `wikib.conf`, `views/` o `_site/`, WikiB los crea automáticamente con la configuración base.

---

## Requisitos

- Compilador **C++20** (`g++ >= 11`, `clang++ >= 14` o MSVC equivalente)
- **CMake >= 3.20** y **Ninja** (o `make`)
- *(Opcional)* Motor LaTeX del sistema (`pdflatex`, `lualatex`, `xelatex` o `make4ht`) para compilar proyectos `.tex` complejos con paquetes y diagramas TikZ.

---

## Compilación y ejecución

### Compilar con Ninja (recomendado)
```bash
cmake -S . -B build -G Ninja
cmake --build build
```

### Compilar con Make
```bash
cmake -S . -B build
cmake --build build
```

### Ejecutar tests unitarios
```bash
ctest --test-dir build --output-on-failure
```

### Generar la wiki
```bash
# Usa wikib.conf por defecto (si no existe, lo crea automáticamente)
./build/wikib

# Con salida detallada
./build/wikib --verbose
```

### Previsualizar la wiki en local
```bash
python3 -m http.server 8080 --directory _site
```
Luego abre <http://localhost:8080> en tu navegador.

---

## Comandos y opciones CLI

Todas las opciones de línea de comandos sobrescriben temporalmente los valores de `wikib.conf`:

| Opción | Descripción |
| --- | --- |
| `-c`, `--config <ruta>` | Ruta a un archivo de configuración personalizado (por defecto `wikib.conf`). |
| `-i`, `--views <ruta>` | Carpeta de entrada con el contenido de la wiki (por defecto `views`). |
| `-o`, `--output <ruta>` | Carpeta de salida donde se genera la web (por defecto `_site`). |
| `-t`, `--templates <ruta>` | Carpeta de plantillas HTML (`base.html`, `directory_index.html`). |
| `-a`, `--assets <ruta>` | Carpeta de assets estáticos (`css/`, `js/`, imágenes). |
| `--latex-mode <modo>` | Modo de compilación LaTeX: `auto` \| `system` \| `native`. |
| `--latex-cmd <cmd>` | Motor LaTeX preferido: `auto` \| `make4ht` \| `htlatex` \| `pdflatex` \| `lualatex` \| `xelatex`. |
| `--custom-home <ruta>` | Activa una página de inicio personalizada (`.html` o `.md`). |
| `--clean` | Limpia la carpeta de salida antes de generar la web. |
| `-v`, `--verbose` | Muestra trazas detalladas de cada archivo procesado. |
| `-h`, `--help` | Muestra la ayuda completa de comandos. |

### Ejemplos de uso por CLI
```bash
# Usar carpetas personalizadas
./build/wikib --views ./mis-apuntes --output ./public --clean

# Forzar el conversor LaTeX nativo en C++ (sin llamar a pdflatex)
./build/wikib --latex-mode native

# Activar la página de inicio personalizada
./build/wikib --custom-home templates/home.html
```

---

## Archivo de configuración (`wikib.conf`)

Si ejecutas `./build/wikib` y no existe `wikib.conf`, se crea automáticamente con estos valores base:

```ini
views_dir = views
output_dir = _site
templates_dir = templates
assets_dir = assets

site_title = Base de Conocimiento
root_breadcrumb_name = Inicio
language = es

# Página de inicio personalizada (opcional)
custom_home_enabled = false
custom_home_file = templates/home.html

# Modo LaTeX: auto | system | native
latex_mode = auto
latex_command = auto

clean_output = true
verbose = false
```

### Página de inicio personalizada
Cuando `custom_home_enabled = true`:
- Si `custom_home_file` es un **fragmento HTML o Markdown** (como [`templates/home.html`](templates/home.html)), se envuelve en el layout de la wiki (`base.html`). Puedes incluir `{{children_list}}` donde quieras insertar el listado automático de secciones.
- Si `custom_home_file` es un **documento HTML completo** (empieza por `<!DOCTYPE html>` o `<html>`), se usa directamente como portada `/index.html` (también admite `{{children_list}}` y `{{site_title}}`).

---

## Cómo estructurar `views/`

WikiB refleja la jerarquía de carpetas de `views/` directamente en `_site/`:

```text
views/
├── _index.html                     # (Opcional) Introducción personalizada para la raíz /
├── 01-guia-rapida.md               # -> _site/01-guia-rapida.html
├── 02-notas.txt                    # -> _site/02-notas.html (texto plano)
├── computacion/                    # -> _site/computacion/index.html (automático)
│   ├── 01-introduccion.md          # -> _site/computacion/01-introduccion.html
│   ├── 02-variables.html           # -> _site/computacion/02-variables.html
│   └── 03-poo/                     # -> _site/computacion/03-poo/index.html (automático)
│       └── 01-clases.md            # -> _site/computacion/03-poo/01-clases.html
└── ejemplos-latex/                 # -> _site/ejemplos-latex/index.html (automático)
    ├── 01-arquitectura.tex         # Archivo raíz (\documentclass) -> compila todo el proyecto
    ├── secciones/                  # Subcarpeta interna: NO genera index.html ni páginas sueltas
    │   ├── 01-intro.tex            # Incluido con \input{secciones/01-intro}
    │   └── 02-diagramas.tex
    └── figuras/                    # Subcarpeta interna de figuras / TikZ
        └── pipeline-wikib.tex
```

### Reglas y convenciones
1. **Ordenación natural**: Los prefijos numéricos (`01-`, `02-`, `10-`) ordenan archivos y carpetas de forma numérica natural y se eliminan automáticamente al generar el título visible (`02-variables-y-tipos.md` → `Variables Y Tipos`).
2. **Frontmatter YAML opcional** (en `.md`, `.html`, `.txt` y `_index.*`):
   ```yaml
   ---
   title: "1.1 Introducción a C++"
   order: 1
   tags: [cpp, fundamentos]
   ---
   ```
3. **Introducciones de carpeta (`_index.md` / `_index.html`)**: Si una carpeta contiene `_index.md` o `_index.html`, su contenido se renderiza como cabecera del `index.html` de esa carpeta y el listado de hijos se añade automáticamente (o en la posición exacta de `{{children_list}}`).
4. **Proyectos LaTeX multi-archivo**:
   - Solo los `.tex` con `\documentclass` se tratan como documentos raíz.
   - Los subarchivos referenciados con `\input`, `\include` o `\subfile` (y cualquier `.tex` sin `\documentclass` dentro de la carpeta del proyecto) se ignoran como páginas independientes.
   - Las subcarpetas que solo contienen subarchivos `.tex` o figuras del proyecto no generan índices vacíos en la wiki.
5. **Recursos estáticos locales**: Cualquier imagen o archivo adicional dentro de `views/` (`.png`, `.svg`, `.jpg`, `.pdf`, etc.) se copia automáticamente a su ruta equivalente en `_site/`.

---

## Arquitectura del proyecto

```text
WikiB/
├── CMakeLists.txt
├── wikib.conf
├── include/wikib/
│   ├── core/          # Config, ConfigLoader, PathUtils, NaturalSort, Logger
│   ├── model/         # Metadata, Node, SiteTree
│   ├── scanner/       # ContentScanner
│   ├── pdf/           # Subsistema PDF modularizado (PdfViewerRenderer, PdfParser)
│   ├── latex/         # Subsistema LaTeX modularizado (TextUtils, IncludeResolver, DependencyScanner, TableRenderer, NativeConverter, SystemCompiler, LatexParser)
│   ├── parser/        # IParser, ParserRegistry, Frontmatter, Markdown, Html, Text
│   ├── navigation/    # BreadcrumbBuilder, SidebarBuilder, SequenceBuilder
│   ├── render/        # TemplateEngine, IndexRenderer, PageRenderer
│   ├── generator/     # SiteGenerator, AssetCopier
│   └── cli/           # CliParser
├── src/               # Implementación espejo (.cpp) + main.cpp
├── templates/         # base.html, directory_index.html, home.html
├── assets/            # style.css, course.js
└── tests/             # Tests unitarios (CTest)
```

---

## Licencia y contribuciones

Este proyecto se distribuye bajo la licencia **GNU GPLv3** (ver [LICENSE](LICENSE) y [NOTICE](NOTICE)).

- Guía de contribución: [CONTRIBUTING.md](CONTRIBUTING.md)
- Contribuidores: [CONTRIBUTORS.md](CONTRIBUTORS.md)
- Política de seguridad: [SECURITY.md](SECURITY.md)
