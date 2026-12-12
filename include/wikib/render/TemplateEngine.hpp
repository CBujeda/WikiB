#pragma once

#include <string>
#include <unordered_map>

namespace wikib::render {

class TemplateEngine {
public:
    using Context = std::unordered_map<std::string, std::string>;

    /// Replaces `{{key}}` placeholders in `templateText` with values from `context`.
    static std::string render(const std::string& templateText, const Context& context);
};

} // namespace wikib::render
