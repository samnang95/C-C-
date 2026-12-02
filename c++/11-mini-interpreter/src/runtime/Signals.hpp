#pragma once

#include "runtime/Value.hpp"

namespace minilang {

// Control-flow signals unwound through the C++ stack. They deliberately do not derive from
// std::exception so generic error handlers never swallow them. The parser guarantees they
// are only thrown where an enclosing function or loop will catch them.
struct ReturnSignal {
    Value value;
};
struct BreakSignal {};
struct ContinueSignal {};

} // namespace minilang
