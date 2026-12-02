#pragma once

#include "runtime/Value.hpp"

#include <memory>
#include <string>
#include <unordered_map>

namespace minilang {

// A lexical scope: a table of variables plus a link to the enclosing scope.
class Environment {
public:
    explicit Environment(std::shared_ptr<Environment> enclosing = nullptr);

    // Creates (or redefines) a variable in this scope.
    void define(const std::string& name, Value value);
    // Looks the name up through the scope chain; throws a RuntimeError if undefined.
    Value get(const std::string& name, int line) const;
    // Updates the nearest existing binding; throws a RuntimeError if undefined.
    void assign(const std::string& name, Value value, int line);

    const std::unordered_map<std::string, Value>& values() const { return values_; }

private:
    std::shared_ptr<Environment> enclosing_;
    std::unordered_map<std::string, Value> values_;
};

} // namespace minilang
