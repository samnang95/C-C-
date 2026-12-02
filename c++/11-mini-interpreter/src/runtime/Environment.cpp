#include "runtime/Environment.hpp"

#include "core/ScriptError.hpp"

#include <utility>

namespace minilang {

Environment::Environment(std::shared_ptr<Environment> enclosing) : enclosing_(std::move(enclosing)) {}

void Environment::define(const std::string& name, Value value) { values_[name] = std::move(value); }

Value Environment::get(const std::string& name, int line) const {
    for (const Environment* env = this; env != nullptr; env = env->enclosing_.get()) {
        const auto it = env->values_.find(name);
        if (it != env->values_.end()) {
            return it->second;
        }
    }
    throw ScriptError(ErrorKind::Runtime, line, "Undefined variable '" + name + "'");
}

void Environment::assign(const std::string& name, Value value, int line) {
    for (Environment* env = this; env != nullptr; env = env->enclosing_.get()) {
        const auto it = env->values_.find(name);
        if (it != env->values_.end()) {
            it->second = std::move(value);
            return;
        }
    }
    throw ScriptError(ErrorKind::Runtime, line,
                      "Undefined variable '" + name + "' (declare it first with 'let')");
}

} // namespace minilang
