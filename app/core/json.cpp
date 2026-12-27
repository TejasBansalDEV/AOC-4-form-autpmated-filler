#include "json.h"

namespace aoc {

namespace {

struct Parser {
    string_view s;
    size_t at = 0;
    int depth = 0;

    [[noreturn]] void bad() { throw Fail("The file is damaged and cannot be read."); }
    void space() { while (at < s.size() && isSpace(s[at])) at++; }
    char peek() { space(); if (at >= s.size()) bad(); return s[at]; }
    void want(char c) { if (peek() != c) bad(); at++; }

    unsigned hex4() {
        if (at + 4 > s.size()) bad();
        unsigned v = 0;
        for (int i = 0; i < 4; i++) {
            char c = lower(s.substr(at++, 1))[0];
            if (isDigit(c)) v = v * 16 + (c - '0'); else if (c >= 'a' && c <= 'f') v = v * 16 + (c - 'a' + 10); else bad();
        }
        return v;
    }

    string text() {
        want('"');
        string r;
        for (;;) {
            if (at >= s.size()) bad();
            char c = s[at++];
            if (c == '"') return r;
            if (c != '\\') { r += c; continue; }
            if (at >= s.size()) bad();
            c = s[at++];
            switch (c) {
                case 'n': r += '\n'; break;
                case 'r': r += '\r'; break;
                case 't': r += '\t'; break;
                case 'b': r += '\b'; break;
                case 'f': r += '\f'; break;
                case 'u': {
                    unsigned v = hex4();
                    if (v >= 0xD800 && v < 0xDC00 && at + 6 <= s.size() && s[at] == '\\' && s[at + 1] == 'u') {
                        size_t back = at;
                        at += 2;
                        unsigned low = hex4();
                        if (low >= 0xDC00 && low < 0xE000) v = 0x10000 + ((v - 0xD800) << 10) + (low - 0xDC00); else at = back;
                    }
                    appendUtf8(r, v >= 0xD800 && v < 0xE000 ? 0xFFFD : v);
                    break;
                }
                default: r += c;
            }
        }
    }

    Json value() {
        if (++depth > 200) bad();
        Json j;
        char c = peek();
        if (c == '{') {
            j.kind = Json::Object;
            at++;
            if (peek() == '}') at++;
            else for (;;) {
                string name = (peek(), text());
                want(':');
                j.fields.emplace_back(name, value());
                if (peek() == ',') { at++; continue; }
                want('}');
                break;
            }
        } else if (c == '[') {
            j.kind = Json::List;
            at++;
            if (peek() == ']') at++;
            else for (;;) {
                j.items.push_back(value());
                if (peek() == ',') { at++; continue; }
                want(']');
                break;
            }
        } else if (c == '"') { j.kind = Json::Text; j.text = text(); }
        else {
            size_t from = at;
            while (at < s.size() && (isAlnum(s[at]) || s[at] == '-' || s[at] == '+' || s[at] == '.')) at++;
            string w(s.substr(from, at - from));
            if (w == "true" || w == "false") { j.kind = Json::Bool; j.yes = w == "true"; j.text = w; }
            else if (w == "null") j.kind = Json::Null;
            else if (!w.empty() && (isDigit(w[0]) || w[0] == '-')) { j.kind = Json::Number; j.text = w; }
            else bad();
        }
        depth--;
        return j;
    }
};

} // namespace

Json Json::parse(string_view s) {
    Parser p{ s };
    Json j = p.value();
    p.space();
    if (p.at != s.size()) p.bad();
    return j;
}

const Json* Json::get(string_view name) const {
    for (auto& f : fields) if (f.first == name) return &f.second;
    return nullptr;
}

string Json::str(string_view name) const {
    const Json* j = get(name);
    return j ? j->text : "";
}

string quoteJson(string_view s) {
    string r = "\"";
    for (char c : s) {
        switch (c) {
            case '"': r += "\\\""; break;
            case '\\': r += "\\\\"; break;
            case '\n': r += "\\n"; break;
            case '\r': r += "\\r"; break;
            case '\t': r += "\\t"; break;
            default:
                if ((unsigned char)c < 32) { char b[8]; snprintf(b, sizeof b, "\\u%04x", c); r += b; }
                else r += c;
        }
    }
    return r + "\"";
}

} // namespace aoc
