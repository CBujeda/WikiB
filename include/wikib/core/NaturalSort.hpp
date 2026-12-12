#pragma once

#include <string_view>

namespace wikib::core {

/// Compares two strings using natural numeric ordering (e.g. "02-a" < "10-b").
bool naturalLess(std::string_view a, std::string_view b);

} // namespace wikib::core
