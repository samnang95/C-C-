#pragma once

#include "runtime/Environment.hpp"

#include <string>
#include <unordered_set>

namespace minilang {

// Defines the standard library (print, len, str, num, type, push, pop, range, clock,
// sqrt, floor, abs, input) in `globals` and records each name in `names`.
void installBuiltins(Environment& globals, std::unordered_set<std::string>& names);

} // namespace minilang
