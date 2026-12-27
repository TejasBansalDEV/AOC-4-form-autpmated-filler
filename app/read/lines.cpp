#include "lines.h"

#include <algorithm>
#include <cmath>

namespace aoc {

string Line::text() const {
    string s;
    for (const Tok& t : toks) s += (s.empty() ? "" : " ") + t.text;
    return s;
}

/// Part of a figure: digits, commas, points and brackets only.
static bool figure(const string& s) {
    bool any = false;
    for (size_t i = 0; i < s.size(); i++) {
        char c = s[i];
        if (i == 0 && (c == '(' || c == '-')) continue;
        if (c == ')' && i + 1 == s.size()) { any = true; continue; }
        if (!isDigit(c) && c != ',' && c != '.') return false;
        any = true;
    }
    return any;
}

static bool isYear(string_view s) { return s.size() == 4 && (s.substr(0, 2) == "20" || s.substr(0, 2) == "19") && isDigit(s[2]) && isDigit(s[3]); }

/// "31 March 2026 | As at 31 March 2025": a date is complete and the heading of the next column begins.
static bool nextHeading(const string& last, const string& word) {
    string a = lower(last), b = lower(word);
    while (!b.empty() && !isAlnum(b.back())) b.pop_back();
    if (b == "as" && (a == "note" || a == "notes" || a == "note no" || a == "note no." || a == "notes no." || a == "particulars" || a == "sch." || a == "schedule")) return true;
    if (a.size() < 8 || !isYear(string_view(a).substr(a.size() - 4)) || isAlnum(a[a.size() - 5])) return false;
    return b == "as" || b == "31" || b == "31st" || b == "march" || b == "year" || b == "fy" || (b == "for" && has(a, "for the year")) || dates::parse(word).has_value();
}
static bool endsWithMonth(string s) {
    while (!s.empty() && !isAlnum(s.back())) s.pop_back();
    s = lower(s.substr(s.find_last_of(' ') + 1));
    if (s.size() < 3) return false;
    for (const char* m : { "january", "february", "march", "april", "may", "june", "july", "august", "september", "october", "november", "december" }) if (starts(m, s)) return true;
    return false;
}

vector<Line> linesOf(vector<Seen> words, int page) {
    // "2026As": two headings without a gap
    for (size_t i = 0; i < words.size(); i++) {
        Seen& w = words[i];
        if (w.text.size() < 6 || w.text.size() > 8 || !isYear(string_view(w.text).substr(0, 4)) || lower(w.text.substr(4, 2)) != "as" || (w.text.size() == 8 && lower(w.text.substr(6)) != "at") || w.text.size() == 7) continue;
        Seen second = w;
        second.left = w.left + (w.right - w.left) * 4.0 / (double)w.text.size() + 1;
        second.text = w.text.substr(4);
        w.right = second.left - 1;
        w.text.resize(4);
        words.insert(words.begin() + (long)i + 1, second);
    }
    words.erase(std::remove_if(words.begin(), words.end(), [](const Seen& w) { return trim(w.text).empty(); }), words.end());
    std::stable_sort(words.begin(), words.end(), [](const Seen& a, const Seen& b) { return a.mid < b.mid; });
    struct Group { vector<Seen> w; double sum = 0, high = 0; };
    vector<Group> rows;
    for (const Seen& w : words) {
        if (!rows.empty()) {
            Group& r = rows.back();
            if (std::fabs(r.sum / r.w.size() - w.mid) < std::max(r.high, w.height) * 0.45) { r.w.push_back(w); r.sum += w.mid; r.high = std::max(r.high, w.height); continue; }
        }
        rows.push_back({ { w }, w.mid, w.height });
    }
    vector<Line> out;
    for (Group& g : rows) {
        std::stable_sort(g.w.begin(), g.w.end(), [](const Seen& a, const Seen& b) { return a.left < b.left; });
        Line line;
        line.page = page;
        line.where = "Page " + std::to_string(page);
        double height = 0;
        for (const Seen& w : g.w) height += w.height / g.w.size();
        bool lastFigure = false;
        for (const Seen& w : g.w) {
            bool fig = num::parse(w.text).has_value() || figure(w.text);
            bool join = false;
            string joined;
            if (!line.toks.empty()) {
                Tok& last = line.toks.back();
                double gap = w.left - last.right;
                joined = last.text + (gap > height * 0.12 ? " " : "") + w.text;
                join = fig == lastFigure ? gap < height * (fig ? 0.45 : 0.95) : false;
                string low = lower(w.text);
                if (lastFigure && (low == "dr" || low == "cr" || low == "dr." || low == "cr.") && gap < height * 1.2) join = fig = true;
                if (join && fig && lastFigure) {
                    string tight = replaceAll(joined, " ", "");
                    if (!num::parse(tight) && !figure(tight)) join = false; else joined = tight;
                }
                // "31" in "31 March 2026" is a word of the text, not a figure.
                if (!join && lastFigure && !fig && gap < height * 0.95 && last.text.size() <= 4 && line.toks.size() >= 1 && isDigit(last.text[0]) && isAlpha(w.text[0])) join = true;
                if (!join && !lastFigure && fig && gap < height * 0.5 && w.text.size() <= 5 && !last.text.empty() && w.text.find(',') == string::npos) join = true;
                if (!join && !lastFigure && gap < height * 0.95 && isYear(w.text) && endsWithMonth(last.text)) join = true;
                if (join && gap > -height && nextHeading(last.text, w.text)) join = false;
            }
            if (join) { line.toks.back().text = joined; line.toks.back().right = std::max(line.toks.back().right, w.right); }
            else { Tok t; t.text = w.text; t.left = w.left; t.right = w.right; line.toks.push_back(t); }
            line.toks.back().number = num::parse(line.toks.back().text);
            lastFigure = line.toks.back().number.has_value() || figure(line.toks.back().text);
        }
        line.indent = line.toks.empty() ? 0 : line.toks[0].left;
        out.push_back(std::move(line));
    }
    return out;
}

vector<Line> linesOf(const PdfPage& page, int number) {
    vector<Seen> words;
    // The base line is steady where the height of the letters is not.
    for (const PdfWord& w : page.words) words.push_back({ w.text, w.left, w.right, w.base, std::max(4.0, w.size) });
    return linesOf(words, number);
}

vector<Line> linesOf(const Book& book) {
    vector<Line> out;
    int n = 0;
    for (const Sheet& s : book.sheets) {
        n++;
        int row = -1;
        for (auto& c : s.cells) {
            string t = squeeze(c.second.text);
            if (t.empty()) continue;
            if (c.first.first != row) { row = c.first.first; Line l; l.page = n; l.where = s.name; l.indent = c.first.second + c.second.indent * 0.05; out.push_back(l); }
            Tok k;
            k.text = t;
            // The indent of a cell tells a group from the ledgers in it.
            k.left = k.right = c.first.second + std::min(c.second.indent, 9) * 0.05;
            k.number = c.second.number;
            k.bold = c.second.bold;
            out.back().toks.push_back(k);
        }
    }
    return out;
}

static int digits(const string& s) { return (int)std::count_if(s.begin(), s.end(), isDigit); }

int dropUnsure(vector<Line>& lines) {
    vector<Tok*> all, bad;
    for (Line& l : lines) for (Tok& t : l.toks) {
        if (!t.number || digits(t.text) < 3 || (*t.number > 1990 * One && *t.number < 2100 * One)) continue;
        all.push_back(&t);
        string s = ends(t.text, ")") ? t.text.substr(0, t.text.size() - 1) : t.text;
        bool paise = s.size() > 3 && s[s.size() - 3] == '.' && isDigit(s[s.size() - 2]) && isDigit(s.back());
        if (!paise) bad.push_back(&t);
    }
    if ((all.size() - bad.size()) * 2 <= all.size()) return 0;
    for (Tok* t : bad) { t->number.reset(); t->text = "?"; }
    return (int)bad.size();
}

string fixDigits(const string& s) {
    int real = 0, zeros = 0;
    for (size_t i = 0; i < s.size(); i++) {
        char c = s[i];
        if (isDigit(c)) real++;
        else if (c == 'o' || c == 'O') zeros++;
        else if (c == ',' || c == '.' || (i == 0 && (c == '(' || c == '-')) || (c == ')' && i + 1 == s.size())) continue;
        else return s;
    }
    if (real == 0 && zeros < 2) return s;
    string r = s;
    for (char& c : r) if (c == 'o' || c == 'O') c = '0';
    return r;
}

} // namespace aoc
