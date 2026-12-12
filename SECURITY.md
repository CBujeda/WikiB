# Política de Seguridad / Security Policy

## Español

### Versiones soportadas
**WikiB** se encuentra en desarrollo activo. Se da soporte de seguridad a la rama principal (`main`) y a la última versión publicada en <https://github.com/CBujeda/WikiB>.

### Cómo reportar una vulnerabilidad
**Por favor, no reportes vulnerabilidades de seguridad en Issues públicos ni en Pull Requests abiertos.**

Si detectas un fallo de seguridad (por ejemplo en la invocación de motores LaTeX del sistema en `SystemLatexCompiler`, en el escape de contenido HTML/Markdown/texto plano, en la resolución de rutas/includes de `LatexIncludeResolver` o en la escritura de archivos en `SiteGenerator`), repórtalo de forma privada a través de **GitHub Security Advisories**:

- <https://github.com/CBujeda/WikiB/security/advisories/new>

Por favor, incluye en tu reporte:
1. Descripción clara del problema y su impacto potencial.
2. Módulo afectado (`core`, `scanner`, `parser`, `navigation`, `render`, `generator`, `cli`) y versión o commit (`git rev-parse HEAD`).
3. Pasos detallados para reproducirlo (o prueba de concepto mínima).
4. Si tienes una propuesta de corrección, puedes incluirla en el reporte privado.

Una vez recibido, se revisará el problema y se coordinará la corrección antes de hacerlo público.

---

## English

### Supported Versions
**WikiB** is under active development. Security fixes are applied to the `main` branch and the latest release published at <https://github.com/CBujeda/WikiB>.

### Reporting a Vulnerability
**Please do not report security vulnerabilities through public GitHub Issues or Pull Requests.**

If you discover a security issue (for example in OS LaTeX invocation in `SystemLatexCompiler`, HTML/Markdown/plain-text escaping, path/include resolution in `LatexIncludeResolver`, or file output in `SiteGenerator`), please report it privately via **GitHub Security Advisories**:

- <https://github.com/CBujeda/WikiB/security/advisories/new>

Please include:
1. A clear description of the vulnerability and its potential impact.
2. Affected module (`core`, `scanner`, `parser`, `navigation`, `render`, `generator`, `cli`) and version or commit (`git rev-parse HEAD`).
3. Detailed reproduction steps (or a minimal proof of concept).
4. Any suggested fix, if available.

We will review the report and coordinate a fix before public disclosure.
