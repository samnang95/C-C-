#pragma once

#include "parser/Ast.hpp"
#include "runtime/Environment.hpp"
#include "runtime/Value.hpp"

#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace minilang {

// A built-in function implemented in C++.
class NativeFunction final : public Callable {
public:
    using Fn = std::function<Value(Interpreter&, const std::vector<Value>&, int line)>;

    NativeFunction(std::string name, int arity, Fn fn);

    int arity() const override { return arity_; }
    Value call(Interpreter& interpreter, const std::vector<Value>& args, int line) override;
    std::string name() const override { return name_; }
    std::string describe() const override { return "<builtin " + name_ + ">"; }

private:
    std::string name_;
    int arity_;
    Fn fn_;
};

// A function written in the language; captures its defining scope (closure).
class UserFunction final : public Callable {
public:
    UserFunction(std::string name, std::vector<std::string> params, std::shared_ptr<StmtList> body,
                 std::shared_ptr<Environment> closure);

    int arity() const override { return static_cast<int>(params_.size()); }
    Value call(Interpreter& interpreter, const std::vector<Value>& args, int line) override;
    std::string name() const override { return name_.empty() ? "<lambda>" : name_; }
    std::string describe() const override { return name_.empty() ? "<fn>" : "<fn " + name_ + ">"; }

private:
    std::string name_;
    std::vector<std::string> params_;
    std::shared_ptr<StmtList> body_;
    std::shared_ptr<Environment> closure_;
};

} // namespace minilang
