#pragma once
#include "base.h"

namespace aoc {

struct Section;

struct Col { string suffix, label, type; bool number() const { return type == "amt" || type == "num" || type == "pct" || type == "dec"; } };

/// One line of the form. Its values are kept under key, or key + "." + column suffix.
struct Row {
    string key, no, label, type = "text", group;
    string nature, ctx, ifKey, ifValue;
    vector<std::pair<int, string>> sum; // +1 or -1, and the key to add
    bool required = false, negative = false, automatic = false, may = false, entry = false;
    vector<string> options, aliases;
    vector<Col> cols;
    Section* section = nullptr;

    bool isYear() const { return !cols.empty() && cols[0].suffix == "cy"; }
    bool isTotal() const { return !sum.empty(); }
    /// MCA wants a figure in every amount box, with 0 where nothing applies.
    bool zeroIfNone(const Col& c) const;
    string cellKey(const Col& c) const { return c.suffix.empty() ? key : key + "." + c.suffix; }
    string fullLabel() const { return group.empty() ? label : group + ": " + label; }
};

struct Item { string heading, note; Row* row = nullptr; };
struct Section { string id, title; vector<Item> items; vector<Row*> rows; };

/// The definition of the whole form, read once from aoc4.txt.
struct Form {
    vector<std::unique_ptr<Section>> sections;
    vector<std::unique_ptr<Row>> rows;

    static const Form& get();
    const Row* row(string_view key) const;
    const Row* find(string_view cellKey, const Col** col = nullptr) const;
    const Section* section(string_view id) const;
    string labelOf(const string& cellKey) const;

    explicit Form(const string& text);

private:
    std::map<string, Row*, std::less<>> byKey;
    std::map<string, std::pair<Row*, int>, std::less<>> cells;
};

} // namespace aoc
