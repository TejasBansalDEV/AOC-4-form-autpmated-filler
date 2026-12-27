#include "base.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <ctime>
#include <random>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#else
#include <dirent.h>
#include <sys/stat.h>
#include <unistd.h>
#endif

namespace aoc {

string lower(string_view s) {
    string r(s);
    for (char& c : r) if (c >= 'A' && c <= 'Z') c += 32;
    return r;
}

string upper(string_view s) {
    string r(s);
    for (char& c : r) if (c >= 'a' && c <= 'z') c -= 32;
    return r;
}

// A no-break space is two bytes in UTF-8 and counts as white space here.
static bool nbspAt(string_view s, size_t i) { return i + 1 < s.size() && s[i] == '\xC2' && s[i + 1] == '\xA0'; }

string trim(string_view s) {
    size_t a = 0, b = s.size();
    for (;;) {
        if (a < b && isSpace(s[a])) a++;
        else if (a + 1 < b && nbspAt(s, a)) a += 2;
        else break;
    }
    for (;;) {
        if (b > a && isSpace(s[b - 1])) b--;
        else if (b > a + 1 && nbspAt(s, b - 2)) b -= 2;
        else break;
    }
    return string(s.substr(a, b - a));
}

string squeeze(string_view s) {
    string r;
    bool gap = false;
    for (size_t i = 0; i < s.size(); i++) {
        if (isSpace(s[i])) { gap = true; continue; }
        if (nbspAt(s, i)) { gap = true; i++; continue; }
        if (gap && !r.empty()) r += ' ';
        gap = false;
        r += s[i];
    }
    return r;
}

bool starts(string_view s, string_view with) { return s.size() >= with.size() && s.substr(0, with.size()) == with; }
bool ends(string_view s, string_view with) { return s.size() >= with.size() && s.substr(s.size() - with.size()) == with; }
bool has(string_view s, string_view part) { return s.find(part) != string_view::npos; }

vector<string> split(string_view s, char at) {
    vector<string> r;
    size_t from = 0;
    for (;;) {
        size_t to = s.find(at, from);
        if (to == string_view::npos) { r.emplace_back(s.substr(from)); return r; }
        r.emplace_back(s.substr(from, to - from));
        from = to + 1;
    }
}

string join(const vector<string>& parts, string_view with) {
    string r;
    for (size_t i = 0; i < parts.size(); i++) { if (i) r += with; r += parts[i]; }
    return r;
}

string replaceAll(string s, string_view from, string_view to) {
    if (from.empty()) return s;
    for (size_t at = 0; (at = s.find(from, at)) != string::npos; at += to.size()) s.replace(at, from.size(), to);
    return s;
}

void appendUtf8(string& out, uint32_t c) {
    if (c < 0x80) out += (char)c;
    else if (c < 0x800) { out += (char)(0xC0 | c >> 6); out += (char)(0x80 | (c & 63)); }
    else if (c < 0x10000) { out += (char)(0xE0 | c >> 12); out += (char)(0x80 | (c >> 6 & 63)); out += (char)(0x80 | (c & 63)); }
    else { out += (char)(0xF0 | c >> 18); out += (char)(0x80 | (c >> 12 & 63)); out += (char)(0x80 | (c >> 6 & 63)); out += (char)(0x80 | (c & 63)); }
}

uint32_t nextChar(string_view s, size_t& at) {
    unsigned char c = s[at++];
    if (c < 0x80) return c;
    int more = c >= 0xF0 && c < 0xF5 ? 3 : c >= 0xE0 && c < 0xF0 ? 2 : c >= 0xC2 && c < 0xE0 ? 1 : -1;
    if (more < 0) return 0xFFFD;
    uint32_t v = c & (0x3F >> more);
    size_t p = at;
    for (int i = 0; i < more; i++, p++) {
        if (p >= s.size() || ((unsigned char)s[p] & 0xC0) != 0x80) return 0xFFFD;
        v = v << 6 | ((unsigned char)s[p] & 63);
    }
    if ((more == 2 && (v < 0x800 || (v >= 0xD800 && v < 0xE000))) || (more == 3 && (v < 0x10000 || v > 0x10FFFF))) return 0xFFFD;
    at = p;
    return v;
}

bool validUtf8(string_view s) {
    for (size_t i = 0; i < s.size();) {
        bool real = starts(s.substr(i), "\xEF\xBF\xBD");
        if (nextChar(s, i) == 0xFFFD && !real) return false;
    }
    return true;
}

uint32_t cp1252(unsigned char c) {
    static const uint16_t high[32] = { 0x20AC, 0x81, 0x201A, 0x0192, 0x201E, 0x2026, 0x2020, 0x2021, 0x02C6, 0x2030, 0x0160, 0x2039, 0x0152, 0x8D, 0x017D, 0x8F,
        0x90, 0x2018, 0x2019, 0x201C, 0x201D, 0x2022, 0x2013, 0x2014, 0x02DC, 0x2122, 0x0161, 0x203A, 0x0153, 0x9D, 0x017E, 0x0178 };
    return c >= 0x80 && c < 0xA0 ? high[c - 0x80] : c;
}

string fromUtf16(const std::u16string& s) {
    string r;
    for (size_t i = 0; i < s.size(); i++) {
        uint32_t c = s[i];
        if (c >= 0xD800 && c < 0xDC00 && i + 1 < s.size() && s[i + 1] >= 0xDC00 && s[i + 1] < 0xE000) c = 0x10000 + ((c - 0xD800) << 10) + (s[++i] - 0xDC00);
        else if (c >= 0xD800 && c < 0xE000) c = 0xFFFD;
        appendUtf8(r, c);
    }
    return r;
}

string fromUtf16(const string& bytes, bool big) {
    std::u16string u;
    for (size_t i = 0; i + 1 < bytes.size(); i += 2) {
        unsigned char a = bytes[i], b = bytes[i + 1];
        u += (char16_t)(big ? a << 8 | b : b << 8 | a);
    }
    return fromUtf16(u);
}

std::u16string toUtf16(string_view s) {
    std::u16string r;
    for (size_t i = 0; i < s.size();) {
        uint32_t c = nextChar(s, i);
        if (c >= 0x10000) { c -= 0x10000; r += (char16_t)(0xD800 + (c >> 10)); r += (char16_t)(0xDC00 + (c & 1023)); }
        else r += (char16_t)c;
    }
    return r;
}

string decodeText(const string& b) {
    if (starts(b, "\xEF\xBB\xBF")) return b.substr(3);
    if (starts(b, "\xFF\xFE")) return fromUtf16(b.substr(2), false);
    if (starts(b, "\xFE\xFF")) return fromUtf16(b.substr(2), true);
    // UTF-16 without a mark has a zero in every second byte.
    size_t probe = std::min<size_t>(b.size(), 400) & ~size_t(1), even = 0, odd = 0;
    for (size_t i = 0; i < probe; i++) if (!b[i]) (i & 1 ? odd : even)++;
    if (probe >= 8 && odd * 3 > probe) return fromUtf16(b, false);
    if (probe >= 8 && even * 3 > probe) return fromUtf16(b, true);
    if (validUtf8(b)) return b;
    string r;
    for (unsigned char c : b) appendUtf8(r, cp1252(c));
    return r;
}

string cleanXml(string_view s) {
    string r;
    for (size_t i = 0; i < s.size();) {
        size_t from = i;
        uint32_t c = nextChar(s, i);
        if ((c >= 32 && c != 0xFFFE && c != 0xFFFF) || c == 9 || c == 10 || c == 13) { if (c == 0xFFFD) appendUtf8(r, c); else r += s.substr(from, i - from); }
    }
    return r;
}

string escapeXml(string_view s) {
    string r;
    for (char c : cleanXml(s)) {
        switch (c) {
            case '&': r += "&amp;"; break;
            case '<': r += "&lt;"; break;
            case '>': r += "&gt;"; break;
            case '"': r += "&quot;"; break;
            case '\'': r += "&apos;"; break;
            default: r += c;
        }
    }
    return r;
}

// Labels

static bool roman(string_view s) {
    if (s.empty() || s.size() > 5) return false;
    for (char c : s) if (c != 'i' && c != 'v' && c != 'x') return false;
    return true;
}

/// Length of a numbering mark at the start, such as "(a) ", "ii. ", "12)".
static size_t numbering(string_view s) {
    size_t i = 0;
    bool open = i < s.size() && (s[i] == '(' || s[i] == '[');
    if (open) i++;
    size_t from = i;
    while (i < s.size() && isAlnum(s[i])) i++;
    string_view mark = s.substr(from, i - from);
    bool digits = !mark.empty();
    for (char c : mark) if (!isDigit(c)) digits = false;
    bool ok = (mark.size() == 1 && isAlpha(mark[0])) || (digits && mark.size() <= 2) || roman(mark);
    if (!ok || i >= s.size() || (s[i] != ')' && s[i] != '.' && s[i] != ']')) return 0;
    if (s[i] == '.' && open) return 0;
    if (s[i] == '.' && i + 1 < s.size() && isAlnum(s[i + 1]) && mark.size() == 1 && isAlpha(mark[0])) return 0; // "a.k.a", "i.e"
    i++;
    while (i < s.size() && isSpace(s[i])) i++;
    return i;
}

static bool wordAt(const string& s, size_t at, string_view word) {
    if (s.compare(at, word.size(), word) != 0) return false;
    return (at == 0 || !isAlnum(s[at - 1])) && (at + word.size() >= s.size() || !isAlnum(s[at + word.size()]));
}

static string makeNormal(string_view text) {
    string s = lower(trim(text));
    s = replaceAll(s, "&", " and ");
    s = replaceAll(s, "amortisation", "amortization");
    s = replaceAll(s, "\xE2\x80\x99", "'");
    s = replaceAll(s, "\xE2\x80\x98", "'");
    for (size_t n; (n = numbering(s)) > 0 && n < s.size();) s.erase(0, n);
    while (!s.empty() && (s[0] == '-' || s[0] == '*' || isSpace(s[0]))) s.erase(0, 1);
    // "(refer note 5)", "note no. 5" and "(i - iv)" say nothing about what the line is.
    for (size_t i = 0; i < s.size(); i++) {
        if (wordAt(s, i, "refer") || wordAt(s, i, "refer to")) { s.erase(i); break; }
        if (wordAt(s, i, "note") || wordAt(s, i, "notes")) {
            size_t j = i + 4;
            while (j < s.size() && (isAlpha(s[j]) || isSpace(s[j]) || s[j] == '.') && j < i + 9) j++;
            if (i > 0 && j < s.size() && isDigit(s[j])) { s.erase(i); break; }
        }
        if (s[i] == '(') {
            size_t close = s.find(')', i);
            if (close != string::npos && close - i < 24) {
                string in = trim(string_view(s).substr(i + 1, close - i - 1));
                size_t r = 0;
                while (r < in.size() && (in[r] == 'i' || in[r] == 'v' || in[r] == 'x')) r++;
                size_t t = r;
                while (t < in.size() && isSpace(in[t])) t++;
                if (r > 0 && t < in.size() && (in[t] == '-' || in[t] == '+')) { s.erase(i, close - i + 1); i--; }
            }
        }
    }
    string r;
    bool gap = false;
    for (char c : s) {
        if (!isAlnum(c)) { gap = true; continue; }
        if (gap && !r.empty()) r += ' ';
        gap = false;
        r += c;
    }
    return r;
}

string normal(string_view s) {
    static thread_local std::map<string, string, std::less<>> known;
    auto hit = known.find(s);
    if (hit != known.end()) return hit->second;
    if (known.size() > 50000) known.clear();
    return known[string(s)] = makeNormal(s);
}

static string stem(string w) {
    if (w.size() > 3 && w.back() == 's' && w[w.size() - 2] != 's') w.pop_back();
    return w;
}

static const std::set<string>& words(const string& s) {
    static thread_local std::map<string, std::set<string>> known;
    auto hit = known.find(s);
    if (hit != known.end()) return hit->second;
    if (known.size() > 50000) known.clear();
    std::set<string> r;
    for (const string& w : split(s, ' ')) if (!w.empty()) r.insert(stem(w));
    return known[s] = r;
}

double alike(const string& a, const string& b) {
    if (a == b) return 1;
    const std::set<string> x = words(a), y = words(b);
    for (const char* w : { "non", "total", "before", "due" }) if (x.count(w) != y.count(w)) return 0;
    int both = 0;
    for (const string& w : x) both += (int)y.count(w);
    return both == 0 ? 0 : (double)both / (x.size() + y.size() - both);
}

// Amounts

namespace num {

optional<Dec> parse(string_view text) {
    string s = trim(text);
    if (s.empty() || s.size() > 60) return {};
    s = replaceAll(s, "\xE2\x82\xB9", "");      // rupee sign
    s = replaceAll(s, "\xC2\xA0", " ");
    s = replaceAll(s, "\xE2\x88\x92", "-");     // minus sign
    s = replaceAll(s, "\xE2\x80\x93", "-");     // dashes
    s = replaceAll(s, "\xE2\x80\x94", "-");
    s = replaceAll(s, "`", "");
    s = trim(s);
    string low = lower(s);
    for (const char* unit : { "rs.", "rs", "inr" })
        if (starts(low, unit)) { s = trim(string_view(s).substr(strlen(unit))); low = lower(s); break; }
    if (s.empty()) return {};
    if (s == "-" || s == "--" || low == "nil") return 0;
    bool minus = false;
    if (s.front() == '(' && s.back() == ')') { minus = true; s = trim(string_view(s).substr(1, s.size() - 2)); }
    low = lower(s);
    for (const char* side : { "dr.", "cr.", "dr", "cr" })
        if (ends(low, side)) { s = trim(string_view(s).substr(0, s.size() - strlen(side))); break; }
    if (s.empty()) return {};
    if (s.front() == '-') { minus = !minus; s = trim(string_view(s).substr(1)); }
    else if (s.back() == '-') { minus = !minus; s = trim(string_view(s).substr(0, s.size() - 1)); }
    if (s.empty() || !(isDigit(s[0]) || (s[0] == '.' && s.size() > 1))) return {};
    int64_t whole = 0, part = 0;
    int digits = 0, places = 0;
    bool point = false, half = false;
    for (char c : s) {
        if (c == ',' && !point) continue;
        if (c == '.' && !point) { point = true; continue; }
        if (!isDigit(c)) return {};
        if (!point) { if (whole > 0 || c != '0') digits++; if (digits > 14) return {}; whole = whole * 10 + (c - '0'); }
        else { if (places < 4) part = part * 10 + (c - '0'); else if (places == 4) half = c >= '5'; places++; }
    }
    if (point && places == 0) return {};
    for (int i = places; i < 4; i++) part *= 10;
    Dec v = whole * One + part + (half ? 1 : 0);
    return minus ? -v : v;
}

string raw(Dec v) {
    string s = v < 0 ? "-" : "";
    uint64_t a = v < 0 ? 0 - (uint64_t)v : (uint64_t)v;
    s += std::to_string(a / One);
    int part = (int)(a % One);
    if (part) {
        char b[8];
        snprintf(b, sizeof b, ".%04d", part);
        string f = b;
        while (f.back() == '0') f.pop_back();
        s += f;
    }
    return s;
}

string two(Dec v) {
    uint64_t a = v < 0 ? 0 - (uint64_t)v : (uint64_t)v;
    a = (a + 50) / 100;
    char b[40];
    snprintf(b, sizeof b, "%s%llu.%02d", v < 0 && a ? "-" : "", (unsigned long long)(a / 100), (int)(a % 100));
    return b;
}

string show(Dec v) {
    string s = raw(v), sign, part;
    if (s[0] == '-') { sign = "-"; s.erase(0, 1); }
    size_t dot = s.find('.');
    if (dot != string::npos) { part = s.substr(dot); s.erase(dot); }
    if (s.size() > 3) {
        string head = s.substr(0, s.size() - 3), tail = s.substr(s.size() - 3);
        for (int i = (int)head.size() - 2; i > 0; i -= 2) head.insert(i, ",");
        s = head + "," + tail;
    }
    return sign + s + part;
}

optional<Dec> fromDouble(double v) {
    if (!(std::fabs(v) < 9e13)) return {};
    return (Dec)std::llround(v * One);
}

double toDouble(Dec v) { return (double)v / One; }

optional<Dec> times(Dec a, int64_t whole) {
    if (a == 0 || whole == 0) return 0;
    if (std::llabs(a) > INT64_MAX / std::llabs(whole)) return {};
    return a * whole;
}

} // namespace num

// Dates

namespace dates {

static int monthDays(int y, int m) {
    static const int n[] = { 31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31 };
    return m == 2 && ((y % 4 == 0 && y % 100 != 0) || y % 400 == 0) ? 29 : n[m - 1];
}

bool valid(const Date& d) { return d.y > 1900 && d.y < 2200 && d.m >= 1 && d.m <= 12 && d.d >= 1 && d.d <= monthDays(d.y, d.m); }

static int monthOf(const string& word) {
    static const char* names[] = { "january", "february", "march", "april", "may", "june", "july", "august", "september", "october", "november", "december" };
    if (word.size() < 3) return 0;
    for (int i = 0; i < 12; i++) if (starts(names[i], word)) return i + 1;
    return word == "sept" ? 9 : 0;
}

struct Piece { char kind; int value; size_t digits, from, to; }; // n number, m month name, s one of / - . , o other

static vector<Piece> pieces(string_view s) {
    vector<Piece> r;
    for (size_t i = 0; i < s.size();) {
        size_t from = i;
        if (isDigit(s[i])) {
            int v = 0;
            while (i < s.size() && isDigit(s[i])) { if (v < 100000) v = v * 10 + (s[i] - '0'); i++; }
            size_t n = i - from;
            if (n <= 2 && i + 1 < s.size()) { // 1st, 2nd, 31 st
                string after = lower(s.substr(i, 2));
                if ((after == "st" || after == "nd" || after == "rd" || after == "th") && (i + 2 >= s.size() || !isAlpha(s[i + 2]))) i += 2;
            }
            r.push_back({ 'n', v, n, from, i });
        } else if (isAlpha(s[i])) {
            while (i < s.size() && isAlpha(s[i])) i++;
            string w = lower(s.substr(from, i - from));
            if (int m = monthOf(w)) r.push_back({ 'm', m, 0, from, i });
            else if (w != "st" && w != "nd" && w != "rd" && w != "th" && w != "of" && w != "day") r.push_back({ 'o', 0, 0, from, i });
        } else {
            if (s[i] == '/' || s[i] == '-' || s[i] == '.') r.push_back({ 's', s[i], 0, from, i + 1 });
            else if (!isSpace(s[i]) && s[i] != ',' && s[i] != '\'') r.push_back({ 'o', 0, 0, from, i + 1 });
            i++;
        }
    }
    return r;
}

static int fullYear(const Piece& p) { return p.digits == 4 ? p.value : p.digits == 2 ? 2000 + p.value : 0; }

vector<Date> find(string_view s) {
    vector<Date> r;
    vector<Piece> p = pieces(s);
    auto kind = [&](size_t i) { return i < p.size() ? p[i].kind : '\0'; };
    for (size_t i = 0; i < p.size();) {
        Date d;
        size_t next = 0;
        if (kind(i) == 'n' && kind(i + 1) == 's' && kind(i + 2) == 'n' && kind(i + 3) == 's' && kind(i + 4) == 'n' && p[i + 1].value == p[i + 3].value) {
            if (p[i].digits == 4) d = { p[i].value, p[i + 2].value, p[i + 4].value };
            else d = { fullYear(p[i + 4]), p[i + 2].value, p[i].value };
            next = i + 5;
        } else if (kind(i) == 'n') {
            size_t j = i + 1;
            if (kind(j) == 's') j++;
            if (kind(j) == 'm') {
                size_t k = j + 1;
                while (kind(k) == 's') k++;
                if (kind(k) == 'n') { d = { fullYear(p[k]), p[j].value, p[i].value }; next = k + 1; }
            }
        } else if (kind(i) == 'm' && kind(i + 1) == 'n' && kind(i + 2) == 'n' && p[i + 2].digits == 4) {
            d = { p[i + 2].value, p[i].value, p[i + 1].value };
            next = i + 3;
        }
        if (next && valid(d)) { r.push_back(d); i = next; } else i++;
    }
    return r;
}

optional<Date> parse(string_view s) {
    string t = trim(s);
    if (t.empty() || t.size() > 40) return {};
    vector<Date> found = find(t);
    if (found.size() != 1) return {};
    // Nothing else may stand beside the date.
    for (const Piece& p : pieces(t)) if (p.kind == 'o') return {};
    size_t numbers = 0;
    for (const Piece& p : pieces(t)) numbers += p.kind == 'n';
    return numbers <= 3 ? optional<Date>(found[0]) : optional<Date>();
}

string show(const Date& d) {
    char b[40];
    snprintf(b, sizeof b, "%02d/%02d/%04d", d.d, d.m, d.y);
    return b;
}

int64_t days(const Date& d) {
    int64_t y = d.m <= 2 ? d.y - 1 : d.y, era = y / 400, yoe = y - era * 400;
    int64_t doy = (153 * (d.m + (d.m > 2 ? -3 : 9)) + 2) / 5 + d.d - 1, doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    return era * 146097 + doe - 719468;
}

Date fromDays(int64_t z) {
    z += 719468;
    int64_t era = (z >= 0 ? z : z - 146096) / 146097, doe = z - era * 146097;
    int64_t yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365, doy = doe - (365 * yoe + yoe / 4 - yoe / 100), mp = (5 * doy + 2) / 153;
    int d = (int)(doy - (153 * mp + 2) / 5 + 1), m = (int)(mp < 10 ? mp + 3 : mp - 9);
    return { (int)(yoe + era * 400 + (m <= 2)), m, d };
}

Date addDays(const Date& d, int n) { return fromDays(days(d) + n); }

Date addMonths(const Date& d, int n) {
    int m = d.y * 12 + d.m - 1 + n;
    Date r = { m / 12, m % 12 + 1, 1 };
    r.d = std::min(d.d, monthDays(r.y, r.m));
    return r;
}

Date today() {
    time_t t = time(nullptr);
    tm* l = localtime(&t);
    return { l->tm_year + 1900, l->tm_mon + 1, l->tm_mday };
}

} // namespace dates

// Files

string baseName(const string& p) { size_t at = p.find_last_of("/\\"); return at == string::npos ? p : p.substr(at + 1); }
string folderOf(const string& p) { size_t at = p.find_last_of("/\\"); return at == string::npos ? "" : p.substr(0, at); }
string extension(const string& p) { string n = baseName(p); size_t at = n.find_last_of('.'); return at == string::npos ? "" : lower(n.substr(at)); }

int64_t nowMillis() { return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::system_clock::now().time_since_epoch()).count(); }

string randomId() {
    std::random_device rd;
    string s;
    for (int i = 0; i < 4; i++) { char b[9]; snprintf(b, sizeof b, "%08x", (unsigned)rd()); s += b; }
    return s;
}

#ifdef _WIN32

static std::wstring wide(const string& s) { std::u16string u = toUtf16(s); return std::wstring(u.begin(), u.end()); }
static string narrow(const wchar_t* s) { std::wstring w(s); return fromUtf16(std::u16string(w.begin(), w.end())); }

string joinPath(const string& a, const string& b) { return a.empty() ? b : a.back() == '\\' || a.back() == '/' ? a + b : a + "\\" + b; }

static string reason() {
    wchar_t* text = nullptr;
    DWORD code = GetLastError();
    FormatMessageW(FORMAT_MESSAGE_ALLOCATE_BUFFER | FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS, nullptr, code, 0, (LPWSTR)&text, 0, nullptr);
    string s = text ? trim(narrow(text)) : "error " + std::to_string(code);
    LocalFree(text);
    return s;
}

string readFile(const string& path) {
    HANDLE h = CreateFileW(wide(path).c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, 0, nullptr);
    if (h == INVALID_HANDLE_VALUE) throw Fail(baseName(path) + " could not be opened. " + reason());
    LARGE_INTEGER size;
    GetFileSizeEx(h, &size);
    if (size.QuadPart > 300 * 1024 * 1024) { CloseHandle(h); throw Fail(baseName(path) + " is larger than 300 MB."); }
    string s((size_t)size.QuadPart, 0);
    size_t at = 0;
    DWORD n = 1;
    while (at < s.size() && n > 0) { if (!ReadFile(h, &s[at], (DWORD)std::min<size_t>(s.size() - at, 1 << 24), &n, nullptr)) { string why = reason(); CloseHandle(h); throw Fail(baseName(path) + " could not be read. " + why); } at += n; }
    CloseHandle(h);
    s.resize(at);
    return s;
}

void writeFile(const string& path, const string& bytes) {
    HANDLE h = CreateFileW(wide(path).c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) throw Fail(baseName(path) + " could not be saved. If it is open in another program, close it first. " + reason());
    size_t at = 0;
    while (at < bytes.size()) {
        DWORD n = 0;
        if (!WriteFile(h, bytes.data() + at, (DWORD)std::min<size_t>(bytes.size() - at, 1 << 24), &n, nullptr) || n == 0) { string why = reason(); CloseHandle(h); throw Fail(baseName(path) + " could not be saved. " + why); }
        at += n;
    }
    FlushFileBuffers(h);
    CloseHandle(h);
}

void writeSafely(const string& path, const string& bytes) {
    string tmp = path + ".tmp";
    writeFile(tmp, bytes);
    if (!MoveFileExW(wide(tmp).c_str(), wide(path).c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) {
        string why = reason();
        DeleteFileW(wide(tmp).c_str());
        throw Fail(baseName(path) + " could not be saved. If it is open in another program, close it first. " + why);
    }
}

bool samePath(const string& a, const string& b) {
    BY_HANDLE_FILE_INFORMATION x{}, y{};
    auto info = [](const string& p, BY_HANDLE_FILE_INFORMATION& i) {
        HANDLE h = CreateFileW(wide(p).c_str(), 0, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, 0, nullptr);
        if (h == INVALID_HANDLE_VALUE) return false;
        bool ok = GetFileInformationByHandle(h, &i) != 0;
        CloseHandle(h);
        return ok;
    };
    if (info(a, x) && info(b, y)) return x.dwVolumeSerialNumber == y.dwVolumeSerialNumber && x.nFileIndexHigh == y.nFileIndexHigh && x.nFileIndexLow == y.nFileIndexLow;
    return lower(a) == lower(b);
}
bool fileExists(const string& p) { DWORD a = GetFileAttributesW(wide(p).c_str()); return a != INVALID_FILE_ATTRIBUTES && !(a & FILE_ATTRIBUTE_DIRECTORY); }
bool folderExists(const string& p) { DWORD a = GetFileAttributesW(wide(p).c_str()); return a != INVALID_FILE_ATTRIBUTES && (a & FILE_ATTRIBUTE_DIRECTORY); }

void makeFolder(const string& p) {
    if (p.empty() || folderExists(p)) return;
    string up = folderOf(p);
    if (!up.empty() && up.back() != ':') makeFolder(up);
    if (!CreateDirectoryW(wide(p).c_str(), nullptr) && !folderExists(p)) throw Fail("The folder " + p + " could not be made. " + reason());
}

void removeFile(const string& p) { DeleteFileW(wide(p).c_str()); }
void moveFile(const string& a, const string& b) { if (!MoveFileExW(wide(a).c_str(), wide(b).c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_COPY_ALLOWED)) throw Fail(baseName(a) + " could not be moved. " + reason()); }

vector<string> filesIn(const string& folder, const string& ext) {
    vector<string> r;
    WIN32_FIND_DATAW f;
    HANDLE h = FindFirstFileW(wide(joinPath(folder, "*")).c_str(), &f);
    if (h == INVALID_HANDLE_VALUE) return r;
    do {
        string name = narrow(f.cFileName);
        if (!(f.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) && (ext.empty() || extension(name) == ext)) r.push_back(name);
    } while (FindNextFileW(h, &f));
    FindClose(h);
    std::sort(r.begin(), r.end());
    return r;
}

int64_t fileTime(const string& p) {
    WIN32_FILE_ATTRIBUTE_DATA d;
    if (!GetFileAttributesExW(wide(p).c_str(), GetFileExInfoStandard, &d)) return 0;
    int64_t t = (int64_t)d.ftLastWriteTime.dwHighDateTime << 32 | d.ftLastWriteTime.dwLowDateTime;
    return t / 10000000 - 11644473600LL;
}

string resource(const string& name) {
    HRSRC r = FindResourceW(nullptr, wide(name).c_str(), MAKEINTRESOURCEW(10));
    if (!r) throw Fail("The program file is damaged: " + name + " is missing.");
    HGLOBAL g = LoadResource(nullptr, r);
    return string((const char*)LockResource(g), SizeofResource(nullptr, r));
}

#else

string joinPath(const string& a, const string& b) { return a.empty() ? b : a.back() == '/' ? a + b : a + "/" + b; }

string readFile(const string& path) {
    FILE* f = fopen(path.c_str(), "rb");
    if (!f) throw Fail(baseName(path) + " could not be opened.");
    string s;
    char b[65536];
    size_t n;
    while ((n = fread(b, 1, sizeof b, f)) > 0) s.append(b, n);
    fclose(f);
    return s;
}

void writeFile(const string& path, const string& bytes) {
    FILE* f = fopen(path.c_str(), "wb");
    if (!f) throw Fail(baseName(path) + " could not be saved.");
    size_t n = fwrite(bytes.data(), 1, bytes.size(), f);
    if (fclose(f) != 0 || n != bytes.size()) throw Fail(baseName(path) + " could not be saved.");
}

void writeSafely(const string& path, const string& bytes) { writeFile(path + ".tmp", bytes); moveFile(path + ".tmp", path); }
bool samePath(const string& a, const string& b) { struct stat x, y; return a == b || (stat(a.c_str(), &x) == 0 && stat(b.c_str(), &y) == 0 && x.st_dev == y.st_dev && x.st_ino == y.st_ino); }
bool fileExists(const string& p) { struct stat s; return stat(p.c_str(), &s) == 0 && S_ISREG(s.st_mode); }
bool folderExists(const string& p) { struct stat s; return stat(p.c_str(), &s) == 0 && S_ISDIR(s.st_mode); }
void makeFolder(const string& p) { if (p.empty() || folderExists(p)) return; makeFolder(folderOf(p)); mkdir(p.c_str(), 0755); }
void removeFile(const string& p) { unlink(p.c_str()); }
void moveFile(const string& a, const string& b) { if (rename(a.c_str(), b.c_str()) != 0) throw Fail(baseName(a) + " could not be moved."); }

vector<string> filesIn(const string& folder, const string& ext) {
    vector<string> r;
    DIR* d = opendir(folder.c_str());
    if (!d) return r;
    while (dirent* e = readdir(d)) if (e->d_name[0] != '.' && (ext.empty() || extension(e->d_name) == ext) && fileExists(joinPath(folder, e->d_name))) r.push_back(e->d_name);
    closedir(d);
    std::sort(r.begin(), r.end());
    return r;
}

int64_t fileTime(const string& p) { struct stat s; return stat(p.c_str(), &s) == 0 ? (int64_t)s.st_mtime : 0; }

#ifndef AOC_RES
#define AOC_RES "app/res"
#endif
string resource(const string& name) { return readFile(string(AOC_RES) + "/" + name); }

#endif

} // namespace aoc
