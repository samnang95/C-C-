#include "runtime/Value.hpp"

#include <cmath>
#include <iomanip>
#include <sstream>
#include <utility>

namespace minilang {

namespace {

constexpr int kMaxDisplayDepth = 32;

std::string quote(const std::string& text) {
    std::string out = "\"";
    for (const char c : text) {
        switch (c) {
            case '\n': out += "\\n"; break;
            case '\t': out += "\\t"; break;
            case '\r': out += "\\r"; break;
            case '"': out += "\\\""; break;
            case '\\': out += "\\\\"; break;
            default: out += c;
        }
    }
    return out + "\"";
}

std::string stringify(const Value& value, bool quoteStrings, int depth) {
    if (value.isNil()) return "nil";
    if (value.isBool()) return value.asBool() ? "true" : "false";
    if (value.isNumber()) return formatNumber(value.asNumber());
    if (value.isString()) return quoteStrings ? quote(value.asString()) : value.asString();
    if (value.isCallable()) return value.asCallable()->describe();

    if (depth >= kMaxDisplayDepth) {
        return "[...]";
    }
    std::string out = "[";
    const auto& items = value.asList()->items;
    for (std::size_t i = 0; i < items.size(); ++i) {
        if (i > 0) out += ", ";
        out += stringify(items[i], true, depth + 1);
    }
    return out + "]";
}

} // namespace

std::string formatNumber(double value) {
    if (std::isnan(value)) return "nan";
    if (std::isinf(value)) return value > 0 ? "inf" : "-inf";
    if (std::floor(value) == value && std::fabs(value) < 1e15) {
        return std::to_string(static_cast<long long>(value));
    }
    std::ostringstream os;
    os << std::setprecision(15) << value;
    return os.str();
}

Value::Value(Data data) : data_(std::move(data)) {}

Value Value::nil() { return Value(); }
Value Value::fromBool(bool value) { return Value(Data(std::in_place_type<bool>, value)); }
Value Value::fromNumber(double value) { return Value(Data(std::in_place_type<double>, value)); }
Value Value::fromString(std::string value) { return Value(Data(std::in_place_type<std::string>, std::move(value))); }
Value Value::fromList(std::shared_ptr<ListObject> list) {
    return Value(Data(std::in_place_type<std::shared_ptr<ListObject>>, std::move(list)));
}
Value Value::fromList(std::vector<Value> items) {
    auto list = std::make_shared<ListObject>();
    list->items = std::move(items);
    return fromList(std::move(list));
}
Value Value::fromCallable(std::shared_ptr<Callable> callable) {
    return Value(Data(std::in_place_type<std::shared_ptr<Callable>>, std::move(callable)));
}

bool Value::isNil() const { return std::holds_alternative<std::monostate>(data_); }
bool Value::isBool() const { return std::holds_alternative<bool>(data_); }
bool Value::isNumber() const { return std::holds_alternative<double>(data_); }
bool Value::isString() const { return std::holds_alternative<std::string>(data_); }
bool Value::isList() const { return std::holds_alternative<std::shared_ptr<ListObject>>(data_); }
bool Value::isCallable() const { return std::holds_alternative<std::shared_ptr<Callable>>(data_); }

bool Value::asBool() const { return std::get<bool>(data_); }
double Value::asNumber() const { return std::get<double>(data_); }
const std::string& Value::asString() const { return std::get<std::string>(data_); }
const std::shared_ptr<ListObject>& Value::asList() const { return std::get<std::shared_ptr<ListObject>>(data_); }
const std::shared_ptr<Callable>& Value::asCallable() const { return std::get<std::shared_ptr<Callable>>(data_); }

bool Value::isTruthy() const {
    if (isNil()) return false;
    if (isBool()) return asBool();
    return true;
}

std::string Value::typeName() const {
    if (isNil()) return "nil";
    if (isBool()) return "bool";
    if (isNumber()) return "number";
    if (isString()) return "string";
    if (isList()) return "list";
    return "function";
}

std::string Value::toString() const { return stringify(*this, false, 0); }

std::string Value::repr() const { return stringify(*this, true, 0); }

bool operator==(const Value& lhs, const Value& rhs) {
    if (lhs.data_.index() != rhs.data_.index()) return false;
    if (lhs.isNil()) return true;
    if (lhs.isBool()) return lhs.asBool() == rhs.asBool();
    if (lhs.isNumber()) return lhs.asNumber() == rhs.asNumber();
    if (lhs.isString()) return lhs.asString() == rhs.asString();
    if (lhs.isCallable()) return lhs.asCallable() == rhs.asCallable();

    // Lists compare structurally.
    const auto& a = lhs.asList();
    const auto& b = rhs.asList();
    return a == b || a->items == b->items;
}

} // namespace minilang
