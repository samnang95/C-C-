#include "runtime/Builtins.hpp"

#include "core/ScriptError.hpp"
#include "runtime/Callables.hpp"
#include "runtime/Interpreter.hpp"

#include <chrono>
#include <cctype>
#include <cmath>
#include <cstdlib>
#include <istream>
#include <ostream>

namespace minilang {

namespace {

using Args = std::vector<Value>;

constexpr long long kMaxRangeSize = 10'000'000;

[[noreturn]] void fail(int line, const std::string& message) {
    throw ScriptError(ErrorKind::Runtime, line, message);
}

void expectArgCount(const std::string& fn, const Args& args, std::size_t min, std::size_t max, int line) {
    if (args.size() >= min && args.size() <= max) {
        return;
    }
    const std::string expected =
        min == max ? std::to_string(min) : std::to_string(min) + "-" + std::to_string(max);
    fail(line, "Function '" + fn + "' expects " + expected + " argument(s) but got " + std::to_string(args.size()));
}

double numberArg(const std::string& fn, const Value& value, int line) {
    if (!value.isNumber()) {
        fail(line, "Function '" + fn + "' expects a number, got " + value.typeName());
    }
    return value.asNumber();
}

long long integerArg(const std::string& fn, const Value& value, int line) {
    const double number = numberArg(fn, value, line);
    if (std::floor(number) != number || std::fabs(number) > 1e15) {
        fail(line, "Function '" + fn + "' expects an integer, got " + formatNumber(number));
    }
    return static_cast<long long>(number);
}

const std::shared_ptr<ListObject>& listArg(const std::string& fn, const Value& value, int line) {
    if (!value.isList()) {
        fail(line, "Function '" + fn + "' expects a list, got " + value.typeName());
    }
    return value.asList();
}

Value parseNumber(const std::string& text, int line) {
    const char* begin = text.c_str();
    char* end = nullptr;
    const double number = std::strtod(begin, &end);
    if (end == begin) {
        fail(line, "Cannot convert \"" + text + "\" to number");
    }
    while (*end != '\0' && std::isspace(static_cast<unsigned char>(*end))) {
        ++end;
    }
    if (*end != '\0') {
        fail(line, "Cannot convert \"" + text + "\" to number");
    }
    return Value::fromNumber(number);
}

} // namespace

void installBuiltins(Environment& globals, std::unordered_set<std::string>& names) {
    const auto define = [&](const std::string& name, int arity, NativeFunction::Fn fn) {
        globals.define(name, Value::fromCallable(std::make_shared<NativeFunction>(name, arity, std::move(fn))));
        names.insert(name);
    };

    define("print", -1, [](Interpreter& interp, const Args& args, int) {
        std::ostream& out = interp.output();
        for (std::size_t i = 0; i < args.size(); ++i) {
            if (i > 0) out << ' ';
            out << args[i].toString();
        }
        out << '\n';
        return Value::nil();
    });

    define("len", 1, [](Interpreter&, const Args& args, int line) {
        if (args[0].isString()) return Value::fromNumber(static_cast<double>(args[0].asString().size()));
        if (args[0].isList()) return Value::fromNumber(static_cast<double>(args[0].asList()->items.size()));
        fail(line, "Function 'len' expects a string or list, got " + args[0].typeName());
    });

    define("str", 1, [](Interpreter&, const Args& args, int) { return Value::fromString(args[0].toString()); });

    define("num", 1, [](Interpreter&, const Args& args, int line) {
        const Value& value = args[0];
        if (value.isNumber()) return value;
        if (value.isBool()) return Value::fromNumber(value.asBool() ? 1.0 : 0.0);
        if (value.isString()) return parseNumber(value.asString(), line);
        fail(line, "Cannot convert " + value.typeName() + " to number");
    });

    define("type", 1, [](Interpreter&, const Args& args, int) { return Value::fromString(args[0].typeName()); });

    define("push", 2, [](Interpreter&, const Args& args, int line) {
        listArg("push", args[0], line)->items.push_back(args[1]);
        return args[0];
    });

    define("pop", 1, [](Interpreter&, const Args& args, int line) {
        auto& items = listArg("pop", args[0], line)->items;
        if (items.empty()) {
            fail(line, "Cannot pop from an empty list");
        }
        Value last = items.back();
        items.pop_back();
        return last;
    });

    define("range", -1, [](Interpreter&, const Args& args, int line) {
        expectArgCount("range", args, 1, 2, line);
        long long start = 0;
        long long stop = 0;
        if (args.size() == 1) {
            stop = integerArg("range", args[0], line);
        } else {
            start = integerArg("range", args[0], line);
            stop = integerArg("range", args[1], line);
        }
        if (stop - start > kMaxRangeSize) {
            fail(line, "range() would produce more than " + std::to_string(kMaxRangeSize) + " items");
        }
        auto list = std::make_shared<ListObject>();
        for (long long i = start; i < stop; ++i) {
            list->items.push_back(Value::fromNumber(static_cast<double>(i)));
        }
        return Value::fromList(std::move(list));
    });

    define("clock", 0, [](Interpreter&, const Args&, int) {
        const auto now = std::chrono::steady_clock::now().time_since_epoch();
        return Value::fromNumber(std::chrono::duration<double>(now).count());
    });

    define("sqrt", 1, [](Interpreter&, const Args& args, int line) {
        const double number = numberArg("sqrt", args[0], line);
        if (number < 0) {
            fail(line, "Cannot take sqrt of negative number " + formatNumber(number));
        }
        return Value::fromNumber(std::sqrt(number));
    });

    define("floor", 1, [](Interpreter&, const Args& args, int line) {
        return Value::fromNumber(std::floor(numberArg("floor", args[0], line)));
    });

    define("abs", 1, [](Interpreter&, const Args& args, int line) {
        return Value::fromNumber(std::fabs(numberArg("abs", args[0], line)));
    });

    define("input", -1, [](Interpreter& interp, const Args& args, int line) {
        expectArgCount("input", args, 0, 1, line);
        if (args.size() == 1) {
            interp.output() << args[0].toString() << std::flush;
        }
        std::string text;
        if (!std::getline(interp.input(), text)) {
            return Value::nil();
        }
        return Value::fromString(std::move(text));
    });
}

} // namespace minilang
