#pragma once

#include <filesystem>
#include <optional>
#include <string>
#include <string_view>

namespace wikib::core {

class PathUtils {
public:
    /// Cleans a filename/slug into a readable title (e.g. "02-variables-y-tipos" -> "Variables Y Tipos").
    static std::string cleanDisplayName(std::string_view rawSlug);

    /// Trims leading and trailing ASCII whitespace.
    static std::string trim(std::string_view text);

    /// Converts an ASCII string to lowercase.
    static std::string toLower(std::string_view text);

    /// Escapes HTML special characters (&, <, >, ", ').
    static std::string escapeHtml(std::string_view text);

    /// Converts a relative filesystem path to a POSIX-style web URL starting with '/'.
    static std::string toWebUrl(const std::filesystem::path& relativePath, bool isDirectory);

    /// Reads an entire text file into a std::string. Returns empty string on error.
    static std::string readFile(const std::filesystem::path& path);

    /// Writes a string to a file, creating parent directories if needed.
    static bool writeFile(const std::filesystem::path& path, std::string_view content);

    /// Extrae el contenido interno de la etiqueta HTML `<tagName ...>...</tagName>`
    /// de forma iterativa (insensible a mayúsculas/minúsculas y segura ante documentos grandes).
    static std::optional<std::string> extractHtmlTagContent(std::string_view html,
                                                            std::string_view tagName);
};

} // namespace wikib::core
