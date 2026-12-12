#pragma once

#include "wikib/model/Node.hpp"

#include <filesystem>
#include <functional>
#include <memory>
#include <vector>

namespace wikib::model {

class SiteTree {
public:
    SiteTree();

    Node* root() { return m_root.get(); }
    const Node* root() const { return m_root.get(); }

    /// Adds a static asset discovered inside views/ (images, pdfs, etc.) to copy as-is.
    void addStaticAsset(const std::filesystem::path& sourcePath,
                        const std::filesystem::path& relativePath);

    const std::vector<CompanionFile>& staticAssets() const { return m_staticAssets; }

    /// Sorts all children recursively using metadata.order (if present) then natural sort on slug.
    void sortRecursive();

    /// Visits every node in pre-order (root first).
    void forEachNode(const std::function<void(Node&)>& visitor);
    void forEachNode(const std::function<void(const Node&)>& visitor) const;

private:
    static void sortNode(Node& node);
    static void visitNode(Node& node, const std::function<void(Node&)>& visitor);
    static void visitNodeConst(const Node& node, const std::function<void(const Node&)>& visitor);

    std::unique_ptr<Node> m_root;
    std::vector<CompanionFile> m_staticAssets;
};

} // namespace wikib::model
