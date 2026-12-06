#include "harness/SessionValue.hpp"

#include <cstdlib>
#include <string>
#include <utility>

namespace calcu::harness {

calcu::sessions::Value toSessionValue(const Value& value) {
    using calcu::sessions::Value;
    if (const bool* b = value.boolean()) return Value(*b);
    if (const std::int64_t* i = value.integer()) return Value(*i);
    if (const Decimal* d = value.decimal()) {
        // Read from its text, so it is the double a JSON reader makes of it.
        if (d->places <= 0) return Value(d->units);
        return Value(std::strtod(toText(*d).c_str(), nullptr));
    }
    if (const std::string* s = value.string()) return Value(*s);
    if (const auto* elements = value.elements()) {
        Value::Array out;
        for (const auto& e : *elements) out.push_back(toSessionValue(e));
        return Value(std::move(out));
    }
    if (const auto* members = value.members()) {
        Value::Object out;
        for (const auto& m : *members) out.push_back({m.key, toSessionValue(m.value)});
        return Value(std::move(out));
    }
    return Value();
}

} // namespace calcu::harness
