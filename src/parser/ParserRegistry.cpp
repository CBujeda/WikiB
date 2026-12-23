#include "wikib/parser/ParserRegistry.hpp"

#include "wikib/latex/LatexParser.hpp"
#include "wikib/parser/HtmlParser.hpp"
#include "wikib/parser/MarkdownParser.hpp"
#include "wikib/parser/TextParser.hpp"
#include "wikib/pdf/PdfParser.hpp"

namespace wikib::parser {

ParserRegistry::ParserRegistry() {
    registerParser(model::DocumentFormat::Markdown, std::make_unique<MarkdownParser>());
    registerParser(model::DocumentFormat::Html, std::make_unique<HtmlParser>());
    registerParser(model::DocumentFormat::Latex, std::make_unique<latex::LatexParser>());
    registerParser(model::DocumentFormat::PlainText, std::make_unique<TextParser>());
    registerParser(model::DocumentFormat::Pdf, std::make_unique<pdf::PdfParser>());
}

void ParserRegistry::registerParser(model::DocumentFormat format, std::unique_ptr<IParser> parser) {
    m_parsers[format] = std::move(parser);
}

const IParser* ParserRegistry::getParser(model::DocumentFormat format) const {
    const auto it = m_parsers.find(format);
    return (it != m_parsers.end()) ? it->second.get() : nullptr;
}

} // namespace wikib::parser
