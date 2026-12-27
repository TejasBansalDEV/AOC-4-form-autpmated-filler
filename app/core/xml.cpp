#include "xml.h"

#include <algorithm>

namespace aoc {

static void entity(string_view s, size_t& at, string& out) {
    size_t end = s.find(';', at);
    if (end == string_view::npos || end - at > 10) { out += '&'; at++; return; }
    string_view n = s.substr(at + 1, end - at - 1);
    static const std::map<string, uint32_t, std::less<>> names = { { "amp", '&' }, { "lt", '<' }, { "gt", '>' }, { "quot", '"' }, { "apos", '\'' }, { "nbsp", 0xA0 }, { "ndash", 0x2013 }, { "mdash", 0x2014 }, { "rsquo", 0x2019 }, { "lsquo", 0x2018 } };
    auto hit = names.find(n);
    uint32_t v = 0;
    if (hit != names.end()) v = hit->second;
    else if (n.size() > 1 && n[0] == '#') {
        bool hex = n[1] == 'x' || n[1] == 'X';
        for (size_t i = hex ? 2 : 1; i < n.size() && v < 0x110000; i++) {
            char c = lower(n.substr(i, 1))[0];
            if (isDigit(c)) v = v * (hex ? 16 : 10) + (c - '0');
            else if (hex && c >= 'a' && c <= 'f') v = v * 16 + (c - 'a' + 10);
            else { out += '&'; at++; return; }
        }
        // Tally writes marks such as &#4; that XML does not allow. They carry no meaning.
        if ((v < 32 && v != 9 && v != 10 && v != 13) || v >= 0x110000 || (v >= 0xD800 && v < 0xE000)) { at = end + 1; return; }
    } else { out += '&'; at++; return; }
    appendUtf8(out, v);
    at = end + 1;
}

static string unescape(string_view s) {
    string r;
    for (size_t i = 0; i < s.size();) if (s[i] == '&') entity(s, i, r); else r += s[i++];
    return r;
}

static string local(string_view name) { size_t c = name.find(':'); return string(c == string_view::npos ? name : name.substr(c + 1)); }

static std::unique_ptr<Xml> read(const string& s, bool html) {
    auto root = std::make_unique<Xml>();
    vector<Xml*> open = { root.get() };
    static const std::set<string> empty = { "br", "img", "hr", "meta", "link", "input", "col", "base" };
    size_t i = 0;
    auto bad = [&]() { throw Fail("The file is damaged: it is not complete."); };
    while (i < s.size()) {
        if (s[i] != '<') {
            size_t end = std::min(s.find('<', i), s.size());
            string t = unescape(string_view(s).substr(i, end - i));
            // In HTML the order of text and tags matters, so text gets a place of its own.
            if (html) { auto piece = std::make_unique<Xml>(); piece->name = "#"; piece->text = t; open.back()->kids.push_back(std::move(piece)); }
            else open.back()->text += t;
            i = end;
            continue;
        }
        if (s.compare(i, 4, "<!--") == 0) { size_t e = s.find("-->", i + 4); if (e == string::npos) break; i = e + 3; continue; }
        if (s.compare(i, 9, "<![CDATA[") == 0) { size_t e = s.find("]]>", i); if (e == string::npos) bad(); open.back()->text += s.substr(i + 9, e - i - 9); i = e + 3; continue; }
        if (i + 1 < s.size() && (s[i + 1] == '?' || s[i + 1] == '!')) {
            int depth = 0; // a DTD can hold < > pairs of its own
            while (i < s.size()) { if (s[i] == '<') depth++; if (s[i] == '>' && --depth == 0) { i++; break; } i++; }
            continue;
        }
        size_t from = i++;
        bool closing = i < s.size() && s[i] == '/';
        if (closing) i++;
        size_t n = i;
        while (i < s.size() && !isSpace(s[i]) && s[i] != '>' && s[i] != '/') i++;
        string name = local(string_view(s).substr(n, i - n));
        if (html) name = lower(name);
        if (name.empty()) { open.back()->text += '<'; i = from + 1; continue; }
        if (closing) {
            size_t e = s.find('>', i);
            if (e == string::npos) { if (html) break; bad(); }
            i = e + 1;
            size_t k = open.size();
            while (k > 1 && open[k - 1]->name != name) k--;
            if (k > 1) { while (open.size() >= k) { open.back()->to = open.size() == k ? i : from; open.pop_back(); } }
            else if (!html) bad();
            continue;
        }
        if (html) { // cells and rows are often left open
            auto closeTo = [&](std::initializer_list<const char*> close, std::initializer_list<const char*> stop) {
                for (size_t k = open.size(); k > 1; k--) {
                    for (const char* t : stop) if (open[k - 1]->name == t) return;
                    for (const char* t : close) if (open[k - 1]->name == t) { open.resize(k - 1); return; }
                }
            };
            if (name == "td" || name == "th") closeTo({ "td", "th" }, { "table", "tr" });
            else if (name == "tr") closeTo({ "tr" }, { "table" });
        }
        auto el = std::make_unique<Xml>();
        el->name = name;
        el->from = from;
        bool shut = false;
        for (;;) {
            while (i < s.size() && isSpace(s[i])) i++;
            if (i >= s.size()) { if (html) break; bad(); }
            if (s[i] == '>') { i++; break; }
            if (s[i] == '/') { shut = true; i++; continue; }
            size_t a = i;
            while (i < s.size() && !isSpace(s[i]) && s[i] != '=' && s[i] != '>' && s[i] != '/') i++;
            if (i == a) { i++; continue; }
            string key = local(string_view(s).substr(a, i - a));
            while (i < s.size() && isSpace(s[i])) i++;
            string value;
            if (i < s.size() && s[i] == '=') {
                i++;
                while (i < s.size() && isSpace(s[i])) i++;
                if (i < s.size() && (s[i] == '"' || s[i] == '\'')) {
                    size_t e = s.find(s[i], i + 1);
                    if (e == string::npos) { if (html) { i = s.size(); break; } bad(); }
                    value = unescape(string_view(s).substr(i + 1, e - i - 1));
                    i = e + 1;
                } else { a = i; while (i < s.size() && !isSpace(s[i]) && s[i] != '>') i++; value = s.substr(a, i - a); }
            }
            el->attrs.emplace_back(html ? lower(key) : key, value);
        }
        Xml* p = el.get();
        open.back()->kids.push_back(std::move(el));
        if (shut || (html && empty.count(name))) { p->to = i; if (html && name == "br") p->text = "\n"; continue; }
        p->innerFrom = i;
        if (html && (name == "script" || name == "style")) { size_t e = lower(s).find("</" + name, i); i = e == string::npos ? s.size() : e; continue; }
        if (open.size() > 400) throw Fail("The file is nested too deeply to read.");
        open.push_back(p);
    }
    if (!html && open.size() > 1) bad();
    if (html) return root;
    for (auto& k : root->kids) return std::move(k);
    bad();
    return nullptr;
}

std::unique_ptr<Xml> Xml::parse(const string& s) { return read(s, false); }
std::unique_ptr<Xml> Xml::parseHtml(const string& s) { return read(s, true); }

string Xml::attr(string_view n) const {
    for (auto& a : attrs) if (a.first == n) return a.second;
    return "";
}

const Xml* Xml::kid(string_view n) const {
    for (auto& k : kids) if (k->name == n) return k.get();
    return nullptr;
}

string Xml::all() const {
    string r = text;
    for (auto& k : kids) r += k->all();
    return r;
}

void Xml::each(string_view n, const std::function<void(const Xml&)>& f) const {
    for (auto& k : kids) { if (k->name == n) f(*k); k->each(n, f); }
}

vector<const Xml*> Xml::find(string_view n) const {
    vector<const Xml*> r;
    each(n, [&](const Xml& x) { r.push_back(&x); });
    return r;
}

} // namespace aoc
