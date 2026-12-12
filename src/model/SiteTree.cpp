#include "wikib/model/SiteTree.hpp"

#include "wikib/core/NaturalSort.hpp"

#include <algorithm>

namespace wikib::model {

SiteTree::SiteTree() : m_root(std::make_unique<Node>()) {
    m_root->kind = NodeKind::Directory;
    m_root->slug = "";
    m_root->url = "/";
    m_root->outputRelativePath = "index.html";
}

void SiteTree::addStaticAsset(const std::filesystem::path& sourcePath,
                              const std::filesystem::path& relativePath) {
    m_staticAssets.push_back(CompanionFile{sourcePath, relativePath});
}

void SiteTree::sortRecursive() {
    if (m_root) {
        sortNode(*m_root);
    }
}

void SiteTree::sortNode(Node& node) {
    std::sort(node.children.begin(), node.children.end(),
              [](const std::unique_ptr<Node>& a, const std::unique_ptr<Node>& b) {
                  if (a->metadata.order.has_value() && b->metadata.order.has_value() &&
                      *a->metadata.order != *b->metadata.order) {
                      return *a->metadata.order < *b->metadata.order;
                  }
                  if (a->metadata.order.has_value() != b->metadata.order.has_value()) {
                      return a->metadata.order.has_value();
                  }
                  return core::naturalLess(a->slug, b->slug);
              });

    for (auto& child : node.children) {
        if (child->isDirectory()) {
            sortNode(*child);
        }
    }
}

void SiteTree::forEachNode(const std::function<void(Node&)>& visitor) {
    if (m_root) {
        visitNode(*m_root, visitor);
    }
}

void SiteTree::forEachNode(const std::function<void(const Node&)>& visitor) const {
    if (m_root) {
        visitNodeConst(*m_root, visitor);
    }
}

void SiteTree::visitNode(Node& node, const std::function<void(Node&)>& visitor) {
    visitor(node);
    for (auto& child : node.children) {
        visitNode(*child, visitor);
    }
}

void SiteTree::visitNodeConst(const Node& node, const std::function<void(const Node&)>& visitor) {
    visitor(node);
    for (const auto& child : node.children) {
        visitNodeConst(*child, visitor);
    }
}

} // namespace wikib::model
