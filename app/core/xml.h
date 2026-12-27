#pragma once
#include "base.h"

namespace aoc {

/// An element of an XML or HTML file. Names are kept without their prefix.
struct Xml {
    string name;
    vector<std::pair<string, string>> attrs;
    string text;                 // the text directly inside, before the first child for mixed content
    vector<std::unique_ptr<Xml>> kids;
    size_t from = 0, to = 0;     // where the element stands in the file
    size_t innerFrom = 0;        // just after the start tag; 0 when it is <empty/>

    string attr(string_view name) const;
    const Xml* kid(string_view name) const;
    /// All text inside, in order.
    string all() const;
    void each(string_view name, const std::function<void(const Xml&)>& f) const;
    vector<const Xml*> find(string_view name) const;

    /// Never loads anything from outside and ignores a DTD.
    static std::unique_ptr<Xml> parse(const string& s);
    /// Forgiving reader for HTML files, such as those that Tally exports. Text stands in elements named "#".
    static std::unique_ptr<Xml> parseHtml(const string& s);
};

} // namespace aoc
