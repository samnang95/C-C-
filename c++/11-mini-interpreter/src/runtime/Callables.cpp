#include "runtime/Callables.hpp"

#include "runtime/Interpreter.hpp"
#include "runtime/Signals.hpp"

#include <utility>

namespace minilang {

NativeFunction::NativeFunction(std::string name, int arity, Fn fn)
    : name_(std::move(name)), arity_(arity), fn_(std::move(fn)) {}

Value NativeFunction::call(Interpreter& interpreter, const std::vector<Value>& args, int line) {
    return fn_(interpreter, args, line);
}

UserFunction::UserFunction(std::string name, std::vector<std::string> params, std::shared_ptr<StmtList> body,
                           std::shared_ptr<Environment> closure)
    : name_(std::move(name)), params_(std::move(params)), body_(std::move(body)), closure_(std::move(closure)) {}

Value UserFunction::call(Interpreter& interpreter, const std::vector<Value>& args, int /*line*/) {
    auto scope = std::make_shared<Environment>(closure_);
    for (std::size_t i = 0; i < params_.size(); ++i) {
        scope->define(params_[i], args[i]);
    }
    try {
        interpreter.executeBlock(*body_, std::move(scope));
    } catch (ReturnSignal& signal) {
        return std::move(signal.value);
    }
    return Value::nil();
}

} // namespace minilang
