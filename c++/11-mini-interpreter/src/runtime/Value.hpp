#pragma once

#include <memory>
#include <string>
#include <variant>
#include <vector>

namespace minilang {

class Callable;
class Interpreter;
struct ListObject;

// A dynamically typed runtime value: nil, bool, number, string, list, or function.
// Lists and functions are reference types; everything else is copied by value.
class Value {
public:
    Value() = default;

    static Value nil();
    static Value fromBool(bool value);
    static Value fromNumber(double value);
    static Value fromString(std::string value);
    static Value fromList(std::shared_ptr<ListObject> list);
    static Value fromList(std::vector<Value> items);
    static Value fromCallable(std::shared_ptr<Callable> callable);

    bool isNil() const;
    bool isBool() const;
    bool isNumber() const;
    bool isString() const;
    bool isList() const;
    bool isCallable() const;

    bool asBool() const;
    double asNumber() const;
    const std::string& asString() const;
    const std::shared_ptr<ListObject>& asList() const;
    const std::shared_ptr<Callable>& asCallable() const;

    // Only nil and false are falsy.
    bool isTruthy() const;
    std::string typeName() const;
    // Display form: strings are printed raw ("hi").
    std::string toString() const;
    // Source-like form: strings are quoted ("\"hi\""), used by the REPL and inside lists.
    std::string repr() const;

    friend bool operator==(const Value& lhs, const Value& rhs);
    friend bool operator!=(const Value& lhs, const Value& rhs) { return !(lhs == rhs); }

private:
    using Data = std::variant<std::monostate, bool, double, std::string, std::shared_ptr<ListObject>,
                              std::shared_ptr<Callable>>;

    explicit Value(Data data);

    Data data_;
};

struct ListObject {
    std::vector<Value> items;
};

class Callable {
public:
    virtual ~Callable() = default;

    // Number of required arguments, or -1 if the callable validates its own arguments.
    virtual int arity() const = 0;
    virtual Value call(Interpreter& interpreter, const std::vector<Value>& args, int line) = 0;
    virtual std::string name() const = 0;
    virtual std::string describe() const = 0;
};

// Formats numbers without a trailing ".0" for integral values: 3, 3.5, 1e+20.
std::string formatNumber(double value);

} // namespace minilang
