#pragma once

#include "wikib/model/Metadata.hpp"

#include <filesystem>
#include <memory>
#include <string>
#include <vector>

namespace wikib::model {

enum class NodeKind {
    Directory,
    Document
};

enum class DocumentFormat {
    None,
    Markdown,
    Html,
    Latex,
    PlainText,
    Pdf
};

struct CompanionFile {
    std::filesystem::path sourcePath;
    std::filesystem::path outputRelativePath;
};

struct ExtraPage {
    std::string title;
    std::filesystem::path outputRelativePath;
    std::string htmlBody;
};

struct Node {
    NodeKind kind = NodeKind::Document;
    DocumentFormat format = DocumentFormat::None;

    std::string slug;
    std::string displayTitle;
    std::string url;

    std::filesystem::path sourcePath;         // Absolute/relative path in views/
    std::filesystem::path relativePath;       // Path relative to views/
    std::filesystem::path outputRelativePath; // Path relative to _site/ (e.g. a.html or dir/index.html)

    // Optional custom intro file for directories (_index.md / _index.html / _index.txt)
    std::filesystem::path indexIntroSourcePath;
    DocumentFormat indexIntroFormat = DocumentFormat::None;

    Metadata metadata;
    std::string htmlBody;
    std::vector<CompanionFile> companionFiles;
    std::vector<ExtraPage> extraPages;

    Node* parent = nullptr;
    std::vector<std::unique_ptr<Node>> children;

    bool isDirectory() const { return kind == NodeKind::Directory; }
    bool isDocument() const { return kind == NodeKind::Document; }
    bool isRoot() const { return parent == nullptr; }
};

} // namespace wikib::model
