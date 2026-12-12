#include "wikib/render/TemplateEngine.hpp"

#include "wikib/core/PathUtils.hpp"

namespace wikib::render {

std::string TemplateEngine::render(const std::string& templateText, const Context& context) {
    std::string output;
    output.reserve(templateText.size() + 256);

    std::size_t pos = 0;
    while (pos < templateText.size()) {
        const std::size_t open = templateText.find("{{", pos);
        if (open == std::string::npos) {
            output.append(templateText.substr(pos));
            break;
        }
        output.append(templateText.substr(pos, open - pos));

        const std::size_t close = templateText.find("}}", open + 2);
        if (close == std::string::npos) {
            output.append(templateText.substr(open));
            break;
        }

        const std::string key = core::PathUtils::trim(templateText.substr(open + 2, close - (open + 2)));
        const auto it = context.find(key);
        if (it != context.end()) {
            output.append(it->second);
        }
        pos = close + 2;
    }

    return output;
}

} // namespace wikib::render
