#pragma once

#include "wikib/model/Node.hpp"
#include "wikib/parser/IParser.hpp"

#include <memory>
#include <unordered_map>

namespace wikib::parser {

class ParserRegistry {
public:
    ParserRegistry();

    void registerParser(model::DocumentFormat format, std::unique_ptr<IParser> parser);
    const IParser* getParser(model::DocumentFormat format) const;

private:
    std::unordered_map<model::DocumentFormat, std::unique_ptr<IParser>> m_parsers;
};

} // namespace wikib::parser
