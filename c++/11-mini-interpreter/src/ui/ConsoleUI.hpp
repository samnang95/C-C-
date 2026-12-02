#pragma once

#include "runtime/Value.hpp"

#include <ostream>
#include <string>
#include <utility>
#include <vector>

namespace minilang {

void printBanner(std::ostream& out);
void printHelp(std::ostream& out);
void printHistory(std::ostream& out, const std::vector<std::string>& entries);
void printGlobals(std::ostream& out, const std::vector<std::pair<std::string, Value>>& globals);

// "mini> " for a fresh statement, "...   " while a multi-line statement is being typed.
std::string buildPrompt(bool continuation);

// True when the buffered input has unclosed brackets, an open string, or an open block
// comment, meaning the REPL should keep reading lines before evaluating.
bool needsMoreInput(const std::string& source);

} // namespace minilang
