#include "wikib/core/PathUtils.hpp"

#include <algorithm>
#include <cctype>
#include <fstream>
#include <sstream>

namespace wikib::core {

std::string PathUtils::trim(std::string_view text) {
    std::size_t start = 0;
    while (start < text.size() && std::isspace(static_cast<unsigned char>(text[start]))) {
        ++start;
    }
    std::size_t end = text.size();
    while (end > start && std::isspace(static_cast<unsigned char>(text[end - 1]))) {
        --end;
    }
    return std::string(text.substr(start, end - start));
}

std::string PathUtils::toLower(std::string_view text) {
    std::string out(text);
    std::transform(out.begin(), out.end(), out.begin(), [](unsigned char c) {
        return static_cast<char>(std::tolower(c));
    });
    return out;
}

std::string PathUtils::cleanDisplayName(std::string_view rawSlug) {
    std::string s(rawSlug);

    // Strip known extensions if present
    for (std::string_view ext : {".html", ".md", ".tex", ".txt"}) {
        if (s.size() > ext.size()) {
            const std::string tail = toLower(s.substr(s.size() - ext.size()));
            if (tail == ext) {
                s.erase(s.size() - ext.size());
                break;
            }
        }
    }

    // Strip leading numeric prefixes like "01-", "02_", "03. "
    std::size_t idx = 0;
    while (idx < s.size() && std::isdigit(static_cast<unsigned char>(s[idx]))) {
        ++idx;
    }
    if (idx > 0) {
        while (idx < s.size() && (s[idx] == '-' || s[idx] == '_' || s[idx] == '.' || s[idx] == ' ')) {
            ++idx;
        }
        s.erase(0, idx);
    }

    // Replace '-' and '_' runs with a single space
    std::string normalized;
    normalized.reserve(s.size());
    bool prevSpace = false;
    for (char c : s) {
        if (c == '-' || c == '_') {
            if (!prevSpace) {
                normalized.push_back(' ');
                prevSpace = true;
            }
        } else {
            normalized.push_back(c);
            prevSpace = std::isspace(static_cast<unsigned char>(c)) != 0;
        }
    }

    normalized = trim(normalized);

    // Title-case ASCII word boundaries
    bool newWord = true;
    for (char& c : normalized) {
        unsigned char uc = static_cast<unsigned char>(c);
        if (std::isspace(uc)) {
            newWord = true;
        } else if (newWord) {
            c = static_cast<char>(std::toupper(uc));
            newWord = false;
        }
    }

    return normalized;
}

std::string PathUtils::escapeHtml(std::string_view text) {
    std::string out;
    out.reserve(text.size() + text.size() / 8);
    for (char c : text) {
        switch (c) {
            case '&':  out += "&amp;";  break;
            case '<':  out += "&lt;";   break;
            case '>':  out += "&gt;";   break;
            case '"':  out += "&quot;"; break;
            case '\'': out += "&#39;";  break;
            default:   out.push_back(c); break;
        }
    }
    return out;
}

std::string PathUtils::toWebUrl(const std::filesystem::path& relativePath, bool isDirectory) {
    std::string generic = relativePath.generic_string();
    if (generic.empty() || generic == ".") {
        return "/";
    }
    if (generic.front() != '/') {
        generic.insert(generic.begin(), '/');
    }
    if (isDirectory && generic.back() != '/') {
        generic.push_back('/');
    }
    return generic;
}

std::string PathUtils::readFile(const std::filesystem::path& path) {
    std::ifstream in(path, std::ios::binary);
    if (!in.is_open()) {
        return {};
    }
    std::ostringstream ss;
    ss << in.rdbuf();
    return ss.str();
}

bool PathUtils::writeFile(const std::filesystem::path& path, std::string_view content) {
    if (path.has_parent_path()) {
        std::error_code ec;
        std::filesystem::create_directories(path.parent_path(), ec);
        if (ec) {
            return false;
        }
    }
    std::ofstream out(path, std::ios::binary | std::ios::trunc);
    if (!out.is_open()) {
        return false;
    }
    out.write(content.data(), static_cast<std::streamsize>(content.size()));
    return out.good();
}

} // namespace wikib::core
