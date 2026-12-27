#pragma once
#include "base.h"

namespace aoc {

/// A JSON value. Objects keep the order of the file.
struct Json {
    enum Kind { Null, Bool, Number, Text, List, Object } kind = Null;
    bool yes = false;
    string text; // also the digits of a number
    vector<Json> items;
    vector<std::pair<string, Json>> fields;

    static Json parse(string_view s);
    const Json* get(string_view name) const;
    string str(string_view name) const;
};

string quoteJson(string_view s);

} // namespace aoc
