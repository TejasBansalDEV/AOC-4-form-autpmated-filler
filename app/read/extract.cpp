// Finds the figures of a balance sheet, a profit and loss account and their notes in lines of text.
#include "extract.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>

namespace aoc {

const char* const importTypes = "*.xlsx;*.xlsm;*.xls;*.pdf;*.xml;*.json;*.csv;*.txt;*.html;*.htm;*.ods;*.docx;*.jpg;*.jpeg;*.png;*.bmp;*.tif;*.tiff";

bool canImport(const string& path) {
    string e = extension(path);
    return !e.empty() && has(string(importTypes) + ";", "*" + e + ";");
}

int64_t unitIn(string_view line, bool* said) {
    string s = " " + replaceAll(replaceAll(lower(line), "\xE2\x80\x99", ""), "'", "") + " ";
    for (size_t at = s.find("in "); at != string::npos; at = s.find("in ", at + 1)) {
        if (at > 0 && isAlnum(s[at - 1])) continue;
        size_t i = at + 3;
        // up to three words such as "Indian rupees" can stand in between
        for (int skip = 0; skip < 4; skip++) {
            while (i < s.size() && !isAlnum(s[i])) i++;
            size_t e = i;
            while (e < s.size() && isAlnum(s[e])) e++;
            string w = s.substr(i, e - i);
            if (said) *said = true;
            if (starts(w, "hundred") || w == "00" || w == "00s") return 100;
            if (starts(w, "thousand") || w == "000" || w == "000s") return 1000;
            if (starts(w, "lakh") || starts(w, "lac")) return 100000;
            if (starts(w, "million")) return 1000000;
            if (starts(w, "crore")) return 10000000;
            if (w != "rs" && w != "inr" && w != "rupees" && w != "indian" && w != "absolute" && w != "amount" && w != "the") { if (said) *said = skip > 0 && w.empty(); break; }
            if (said) *said = w != "amount" && w != "the";
            i = e;
        }
    }
    return 1;
}

static bool anyOf(string_view s, std::initializer_list<const char*> words) { for (const char* w : words) if (has(s, w)) return true; return false; }

static const std::map<string, string>& contexts() {
    static const std::map<string, string> m = {
        { "non current liabilities", "ncl" }, { "current liabilities", "cl" }, { "current liabilities and provisions", "cl" }, { "non current assets", "nca" }, { "current assets", "ca" }, { "current assets loans and advances", "ca" },
        { "shareholders funds", "eq" }, { "shareholder s funds", "eq" }, { "shareholders fund", "eq" }, { "shareholder s fund", "eq" }, { "shareholder funds", "eq" }, { "equity", "eq" }, { "equity and liabilities", "eq" }, { "equity and liability", "eq" }, { "shareholders equity", "eq" },
        { "income", "inc" }, { "incomes", "inc" }, { "revenue", "inc" }, { "expenses", "exp" }, { "expenditure", "exp" }, { "expense", "exp" }, { "assets", "nca" }
    };
    return m;
}

string matchRow(const string& label, const string& ctx, const string& part, double* score) {
    string best;
    double top = 0;
    if (label.size() >= 3) for (auto& p : Form::get().rows) {
        const Row& r = *p;
        const string& id = r.section->id;
        if (id != "bs" && id != "pl" && id != "bsparam") continue;
        if (!part.empty() && id != part) continue;
        if (!r.isYear() && r.aliases.empty()) continue;
        if (r.cols[0].type != "amt" && r.cols[0].type != "dec") continue;
        bool same = r.ctx.empty() || ctx.empty() || r.ctx == ctx;
        bool open = same || r.ctx == "eq" || r.ctx == "inc" || r.ctx == "exp";
        string own = normal(r.label);
        double s = open ? alike(label, own) : 0;
        if (label == own) s = 1;
        for (const string& a : r.aliases) {
            if (a[0] == '~') { if (!r.ctx.empty() && r.ctx == ctx && label == normal(string_view(a).substr(1))) s = 1; }
            else if (label == normal(a)) s = std::max(s, same ? 1.0 : 0.9);
            else if (same) s = std::max(s, alike(label, normal(a)) * 0.98);
        }
        if (s > top) { top = s; best = r.key; }
    }
    if (score) *score = top;
    return top >= 0.8 ? best : "";
}

namespace {

enum Part { None, BS, PL, Notes, Flow };

/// The last day that a heading such as "As at 31 March 2026", "FY 2025-26" or "2026" stands for.
optional<Date> yearEnd(const string& s) {
    vector<Date> found = dates::find(s);
    if (!found.empty()) return found.back();
    // 2025-26 and 2026
    for (size_t i = 0; i + 4 <= s.size(); i++) {
        if (s.compare(i, 2, "20") != 0 || !isDigit(s[i + 2]) || !isDigit(s[i + 3]) || (i > 0 && (isAlnum(s[i - 1]) || s[i - 1] == ',' || s[i - 1] == '.')) || (i + 4 < s.size() && isDigit(s[i + 4]))) continue;
        int y = atoi(s.substr(i, 4).c_str());
        size_t j = i + 4;
        while (j < s.size() && (isSpace(s[j]) || s[j] == '-' || s[j] == '/' || (unsigned char)s[j] >= 0x80)) j++;
        size_t e = j;
        while (e < s.size() && isDigit(s[e])) e++;
        if (j > i + 4 && (e - j == 2 || e - j == 4)) { int end = atoi(s.substr(j, e - j).c_str()); if (e - j == 2) end += 2000; if (end == y + 1) return Date{ end, 3, 31 }; }
        string rest = lower(trim(s.substr(0, i) + s.substr(i + 4)));
        int m = 0;
        static const char* const months[] = { "jan", "feb", "mar", "apr", "may", "jun", "jul", "aug", "sep", "oct", "nov", "dec" };
        for (int k = 0; k < 12; k++) if (has(rest, months[k])) m = k + 1;
        if (m) return dates::addDays(dates::addMonths({ y, m, 1 }, 1), -1);
        if (rest.empty() || rest == "fy" || rest == "f.y." || rest == "march" || rest == "(rs.)" || rest == "year") return Date{ y, 3, 31 };
    }
    return {};
}

string unitName(int64_t unit) { return unit == 100 ? "hundreds" : unit == 1000 ? "thousands" : unit == 100000 ? "lakhs" : unit == 1000000 ? "millions" : unit == 10000000 ? "crores" : "rupees"; }

bool smallInt(const Tok& t) { return t.number && *t.number > 0 && *t.number < 100 * One && t.text.find(',') == string::npos && t.text.size() <= 4 && isDigit(t.text[0]); }

/// "(a)", "ii.", "3" and other numbers in front of a label
bool isNumbering(const string& s) {
    string t;
    for (char c : s) if (isAlnum(c)) t += (char)tolower(c); else if (!strchr("()[]. :-", c)) return false;
    if (t.empty() || t.size() > 5) return t.empty();
    bool digits = std::all_of(t.begin(), t.end(), isDigit), roman = t.find_first_not_of("ivx") == string::npos;
    return (digits && t.size() <= 2) || roman || (t.size() == 1);
}

bool letters(const string& s) { int run = 0; for (char c : s) { run = isAlpha(c) || (unsigned char)c >= 0x80 ? run + 1 : 0; if (run >= 2) return true; } return false; }

double median(vector<double> v) { std::sort(v.begin(), v.end()); return v[v.size() / 2]; }

struct Raw {
    Found f;
    Part part = None;
    string ctx, note, normal, under; // the note it stands in and the small heading above it
    double score = 0;
    bool total = false;
    int64_t unit = 1;
    size_t order = 0;
};

string partId(Part p) { return p == BS ? "bs" : p == PL ? "pl" : ""; }

/// What kind of page a heading starts. Sentences in reports are not headings.
optional<Part> titleOf(const string& text, bool figures) {
    string s = normal(text);
    for (const char* w : { "audited ", "standalone ", "abridged ", "provisional ", "draft ", "annexure " }) if (starts(s, w)) s = s.substr(strlen(w));
    size_t words = split(s, ' ').size();
    if (words > 22 || figures) return {};
    if (starts(s, "consolidated ")) return Flow;
    if (has(s, "cash flow") && words < 16) return Flow;
    if (starts(s, "statement of changes in equity")) return Flow;
    if (starts(s, "balance sheet")) { if (words <= 14 && !anyOf(s, { "ratio", "extract", "date" })) return BS; return {}; }
    if (starts(s, "statement of profit") || starts(s, "profit and loss") || starts(s, "statement of income") || starts(s, "income and expenditure account") || starts(s, "profit loss a")) return words <= 20 ? optional<Part>(PL) : optional<Part>();
    if (starts(s, "notes to") || starts(s, "notes forming") || starts(s, "notes on") || starts(s, "schedules forming") || starts(s, "schedules to") || starts(s, "notes annexed") || starts(s, "significant accounting pol") || starts(s, "summary of significant")) return Notes;
    return {};
}

/// Takes "Note 12:" or "12." off a heading. Returns whether a number was there.
bool noteNumber(string& s) {
    string low = lower(s);
    size_t i = 0;
    bool word = false;
    for (const char* w : { "notes", "note", "schedule", "sch" }) if (starts(low, w)) { i = strlen(w); word = true; break; }
    auto skip = [&]() { while (i < s.size() && (isSpace(s[i]) || strchr(".:-", s[i]) || (unsigned char)s[i] >= 0x80)) i++; };
    skip();
    if (word && low.compare(i, 2, "no") == 0) { i += 2; skip(); }
    size_t a = i;
    while (i < s.size() && (isDigit(s[i]) || (s[i] == '.' && i + 1 < s.size() && isDigit(s[i + 1])))) i++;
    if (i == a || i - a > 5) return false;
    if (i < s.size() && isAlpha(s[i]) && (i + 1 >= s.size() || !isAlpha(s[i + 1]))) i++; // 12A
    skip();
    s = trim(s.substr(i));
    return true;
}

struct Reader {
    FoundSet& set;
    bool scanned;
    vector<Raw> raws;
    vector<Ledger> ledgers;
    Part part = None;
    string ctx, pending, note, under;
    int64_t unit = 1;
    bool unitSaid = false;
    size_t lineNo = 0, unitAt = 0;
    double cy = -1, py = -1, noteX = -1;
    double dr = -1, cr = -1, dr2 = -1, cr2 = -1;
    double middle = -1;          // where the right half of an account with two sides starts
    int leftSign = 0;
    bool sided = false;          // amounts carry Dr or Cr
    bool headed = false;
    std::map<int64_t, int> days; // how often each year end heads a column

    Reader(FoundSet& s, bool scan) : set(s), scanned(scan) {}

    void columns(const Line& l) {
        struct Hit { Date d; const Tok* t; };
        vector<Hit> hits;
        // "March, 2026 March, 2025": two headings that stand close together
        vector<Tok> toks;
        for (const Tok& t : l.toks) {
            vector<size_t> ends;
            for (size_t i = 0; i + 4 <= t.text.size(); i++) if ((t.text.compare(i, 2, "20") == 0 || t.text.compare(i, 2, "19") == 0) && isDigit(t.text[i + 2]) && isDigit(t.text[i + 3]) && (i == 0 || isSpace(t.text[i - 1]) || strchr(".,/-", t.text[i - 1])) && (i + 4 == t.text.size() || isSpace(t.text[i + 4]) || t.text[i + 4] == ',' || isAlpha(t.text[i + 4]))) ends.push_back(i + 4);
            string low = lower(t.text);
            if (ends.size() != 2 || t.left == t.right || t.text.size() > 80 || has(low, " to ") || has(low, "-") || has(low, "and")) { toks.push_back(t); continue; }
            double wide = (t.right - t.left) / t.text.size();
            Tok a = t, b = t;
            a.text = t.text.substr(0, ends[0]);
            a.right = t.left + wide * ends[0];
            b.text = trim(t.text.substr(ends[0]));
            b.left = a.right + wide;
            toks.push_back(a);
            toks.push_back(b);
        }
        for (const Tok& t : toks) {
            if (t.text.size() > 60) continue;
            if (auto d = yearEnd(t.text)) if (d->y > 1990 && d->y < 2100) hits.push_back({ *d, &t });
        }
        std::set<int> years;
        for (auto& h : hits) years.insert(h.d.y);
        // A schedule of assets has the opening and the closing day of one year side by side.
        bool schedule = false;
        for (auto& h : hits) if (h.d.m == 4 && h.d.d == 1 && !has(lower(h.t->text), "to")) schedule = true;
        if (years.size() >= 2 && !schedule) {
            int a = *years.rbegin(), b = *std::next(years.rbegin());
            for (auto& h : hits) { if (h.d.y == a) { cy = h.t->right; days[dates::days(h.d)]++; } if (h.d.y == b) py = h.t->right; }
            headed = true;
        } else if (hits.size() == 1 && toks.size() <= 5 && !headed && toks.size() > 1 && hits[0].t != &toks[0]) { cy = hits[0].t->right; py = -1; days[dates::days(hits[0].d)]++; headed = true; }
        else if (years.size() < 2) {
            double c = -1, p = -1;
            for (const Tok& t : l.toks) { string s = lower(t.text); if (s.size() > 45) continue; if (has(s, "current year") || has(s, "current reporting") || s == "this year") c = t.right; if (has(s, "previous year") || has(s, "previous reporting") || s == "last year") p = t.right; }
            if (c >= 0 && p >= 0) { cy = c; py = p; headed = true; }
        }
        for (const Tok& t : l.toks) {
            string s = lower(t.text);
            while (!s.empty() && !isAlpha(s.back())) s.pop_back();
            if (s == "note" || s == "notes" || s == "note no" || s == "notes no" || s == "note nos" || s == "sch" || s == "schedule" || s == "sch no" || s == "schedule no") noteX = t.right;
        }
        // Debit and credit columns. The last pair is the closing balance.
        vector<const Tok*> d, c;
        for (const Tok& t : l.toks) { string s = lower(t.text); if (s.size() > 25) continue; if (starts(s, "debit") || s == "dr" || s == "dr." || starts(s, "dr. ") || starts(s, "dr (")) d.push_back(&t); if (starts(s, "credit") || s == "cr" || s == "cr." || starts(s, "cr. ") || starts(s, "cr (")) c.push_back(&t); }
        if (!d.empty() && d.size() == c.size() && l.toks.size() <= 9) {
            dr = d.back()->right; cr = c.back()->right; dr2 = cr2 = -1;
            if (d.size() == 2 && cy >= 0 && py >= 0) { bool first = std::fabs(cy - d[0]->right) < std::fabs(cy - d[1]->right); dr = d[!first]->right; cr = c[!first]->right; dr2 = d[first]->right; cr2 = c[first]->right; }
            headed = true;
        }
        // Accounts with two sides
        const Tok *a = nullptr, *b = nullptr;
        for (const Tok& t : l.toks) {
            string s = normal(t.text);
            bool lia = starts(s, "liabilities") || s == "capital and liabilities" || s == "equity and liabilities", ass = starts(s, "assets") || s == "properties and assets", par = starts(s, "particulars"), inc = s == "income" || s == "incomes", exp = s == "expenditure" || s == "expenses";
            if (!(lia || ass || par || inc || exp)) continue;
            if (!a) { a = &t; leftSign = ass || inc ? -1 : lia ? 1 : exp ? -1 : 0; if (inc) leftSign = 1; }
            else if (!b && t.left > a->left) b = &t;
        }
        if (a && b && dr < 0) {
            bool sheet = part == BS || (part != PL && has(lower(a->text + b->text), "asset"));
            if (leftSign == 0) leftSign = sheet ? 1 : -1; // liabilities left; in profit and loss the costs stand left
            middle = b->left - (b->left > 40 ? 6 : 0.5);
            headed = true;
        }
    }

    void account(const Line& l) { // one line of an account with two sides
        for (int half = 0; half < 2; half++) {
            string label;
            double indent = 0;
            bool bold = false;
            optional<Dec> v;
            for (const Tok& t : l.toks) {
                if ((t.left >= middle) != (half == 1)) continue;
                if (t.number) { if (!label.empty() && !v) v = t.number; continue; }
                if (!letters(t.text) || v) continue;
                if (label.empty()) { indent = t.left; bold = t.bold; }
                label += (label.empty() ? "" : " ") + t.text;
            }
            string n = normal(label);
            if (starts(n, "to ")) n = n.substr(3), label = trim(label.substr(label.find(' ') + 1));
            else if (starts(n, "by ")) n = n.substr(3), label = trim(label.substr(label.find(' ') + 1));
            if (v && (starts(n, "total") || starts(n, "grand total"))) halfTotal[half] = *v;
            if (!v || label.empty() || starts(n, "total") || starts(n, "grand total") || starts(n, "gross profit") || starts(n, "gross loss") || starts(n, "nett ") || starts(n, "net profit") || starts(n, "net loss") || starts(n, "excess of ") || dates::find(label).size() > 0) continue;
            Ledger g;
            g.name = label;
            g.indent = indent - (half ? middle : 0);
            g.bold = bold;
            int sign = half == 0 ? leftSign : -leftSign;
            g.cy = *v * sign;
            halves[half].push_back(g);
        }
    }
    vector<Ledger> halves[2];
    Dec halfTotal[2] = { 0, 0 };
    void closeAccount() {
        for (int k = 0; k < 2; k++) {
            auto& h = halves[k];
            if (h.empty()) continue;
            Dec sum = 0;
            for (const Ledger& l : h) sum += l.cy.value_or(0);
            vector<Ledger> only = onlyLedgers(h, halfTotal[k] != 0 && std::llabs(sum) == std::llabs(halfTotal[k]));
            ledgers.insert(ledgers.end(), only.begin(), only.end());
            h.clear();
            halfTotal[k] = 0;
        }
    }

    void line(const Line& l) {
        string full = l.text();
        bool figures = false;
        for (const Tok& t : l.toks) if (t.number && !smallInt(t) && !(t.number >= 1990 * One && t.number < 2100 * One)) figures = true;
        bool said = false;
        if (int64_t u = unitIn(full, &said); said && (full.size() < 160 || has(lower(full), "unless")) && (u != 1 || full.size() < 60)) { unit = u; unitSaid = true; unitAt = lineNo; }
        lineNo++;
        if (auto p = titleOf(full, figures)) {
            closeAccount();
            // What the directors' report says of its own table does not hold for the statements.
            if (part == None && lineNo - unitAt > 5) { unit = 1; unitSaid = false; }
            if (*p != part) { ctx.clear(); note.clear(); under.clear(); dr = cr = -1; middle = -1; leftSign = 0; }
            part = *p;
            pending.clear();
        }
        double keep = middle;
        columns(l);
        if (middle != keep) { closeAccount(); return; }
        if (middle >= 0) { account(l); return; }

        // The label is the text in front of the figures.
        string text;
        size_t from = l.toks.size();
        bool bold = false;
        for (size_t i = 0; i < l.toks.size(); i++) {
            const Tok& t = l.toks[i];
            if (t.number) { if (!text.empty()) break; continue; }
            if (text.empty() && isNumbering(t.text)) continue;
            if (letters(t.text)) { if (text.empty()) { from = i; bold = t.bold; } text += (text.empty() ? "" : " ") + t.text; }
        }
        string n = normal(text);
        auto h = contexts().find(n);
        bool heading = h != contexts().end();
        if (heading) { ctx = h->second; if (part == None && (ctx == "ncl" || ctx == "eq" || ctx == "nca")) part = BS; }

        if (dr >= 0 || sided) { ledger(l, text, from, bold); return; }

        // Figures under the headings of the two years
        optional<Dec> a, b;
        const Tok *at = nullptr, *bt = nullptr;
        vector<const Tok*> amounts;
        for (size_t i = 0; i < l.toks.size(); i++) if (l.toks[i].number && (from == l.toks.size() || i > from)) amounts.push_back(&l.toks[i]);
        double gap = py >= 0 ? std::fabs(cy - py) : 0, limit = py >= 0 ? gap * 0.5 : 1e9;
        for (const Tok* t : amounts) {
            if (cy < 0) break;
            double dc = std::fabs(t->right - cy), dp = py >= 0 ? std::fabs(t->right - py) : 1e9, dn = noteX >= 0 ? std::fabs(t->right - noteX) : 1e9, near = std::min(dc, dp);
            if (near > limit || (dn < near && smallInt(*t)) || (smallInt(*t) && near > limit * 0.5)) continue;
            if (dc <= dp) { if (!at || dc < std::fabs(at->right - cy)) { a = t->number; at = t; } }
            else if (!bt || dp < std::fabs(bt->right - py)) { b = t->number; bt = t; }
        }
        vector<const Tok*> big;
        for (const Tok* t : amounts) if (!smallInt(*t) || t->text == "0") big.push_back(t);
        if (py >= 0 && big.size() == 2 && !(a && b)) { bool order = cy < py; a = big[!order]->number; b = big[order]->number; }

        if (part == Notes || part == Flow) {
            string rest = full;
            bool numbered = noteNumber(rest);
            string title = normal(text.empty() ? rest : text);
            if (numbered && !text.empty()) { string t = text; if (noteNumber(t) && !t.empty()) title = normal(t); }
            if (!figures && !title.empty() && title.size() < 90) {
                double s = 0;
                string key = matchRow(title, "", "", &s);
                bool within = !numbered && !note.empty() && (key == "pl.audit_fee" || key == "pl.insurance" || key == "pl.power" || key == "pl.mgr_rem"); // a small heading inside the note
                if (!within && !key.empty() && (s >= 0.9 || (numbered && s >= 0.8)) && Form::get().row(key)->section->id != "bsparam") { note = key; under.clear(); }
                else if (numbered && letters(title) && starts(lower(trim(full)), "note")) { note.clear(); under.clear(); }
                else under = n;
            }
        }
        else {
            string t = full;
            if (!figures && starts(lower(t), "note") && noteNumber(t) && !t.empty()) { closeAccount(); part = Notes; ctx.clear(); note = matchRow(normal(t), "", ""); under.clear(); pending.clear(); return; }
        }

        if (!a && !b) {
            if (scanned && !heading && (part == BS || part == PL || part == None)) {
                string missed = matchRow(n, ctx, partId(part));
                if (!missed.empty() && !Form::get().row(missed)->isTotal()) {
                    Raw r = raw(l, text, n);
                    r.f.hint = "Not read. Type it in.";
                    r.f.target = missed;
                    r.score = 0.8;
                    raws.push_back(r);
                    pending.clear();
                    return;
                }
            }
            if (heading || text.empty()) pending.clear();
            else {
                // The rest of a label that did not fit on the line with the figures
                char c = trim(text)[0];
                if (!raws.empty() && raws.back().order + 1 == count && c >= 'a' && c <= 'z' && raws.back().score < 1) better(raws.back(), raws.back().f.label + " " + text);
                pending = text;
            }
            count++;
            return;
        }
        for (const char* w : { "cin", "din", "udin", "frn", "pan", "membership no", "m no", "registration no", "firm registration", "pin", "phone", "mobile", "tel", "date", "place", "e mail", "email" }) if (n == w || starts(n, string(w) + " ") || ends(n, string(" ") + w)) { pending.clear(); count++; return; }
        // "(B) ..." starts a new label.
        if (text.size() > 3 && text[0] == '(' && (text[2] == ')' || text[3] == ')')) pending.clear();
        if (text.empty()) { if (pending.empty()) { count++; return; } text = pending; n = normal(text); pending.clear(); }
        Raw r = raw(l, text, n);
        r.f.cy = a;
        r.f.py = b;
        if (scanned && py >= 0 && (!a || !b)) r.f.hint = "One figure was not read";
        r.f.target = matchRow(n, ctx, partId(part), &r.score);
        if (!pending.empty()) better(r, pending + " " + text);
        if (n == "total" || n == "grand total") { r.total = true; if (part != Notes && part != Flow) { bool left = ctx == "cl" || ctx == "ncl" || ctx == "eq"; r.f.target = left ? "bs.total_el" : ctx == "ca" || ctx == "nca" ? "bs.total_a" : ctx == "exp" ? "pl.expenses" : ctx == "inc" ? "pl.income" : ""; r.score = 1; } }
        else if (starts(n, "total") || starts(n, "sub total") || starts(n, "grand total")) r.total = true;
        if (part == PL) { if (r.f.target == "pl.revenue" || r.f.target == "pl.other_inc") ctx = "inc"; if (r.f.target == "pl.income") ctx = "exp"; if (r.f.target == "pl.expenses") ctx = "after"; }
        r.order = count++;
        pending.clear();
        raws.push_back(std::move(r));
    }
    size_t count = 0;

    Raw raw(const Line& l, const string& text, const string& n) {
        Raw r;
        r.f.label = text;
        r.f.where = l.where;
        r.f.scanned = scanned;
        r.part = part;
        r.ctx = ctx;
        r.note = part == Notes ? note : "";
        r.under = under;
        r.normal = n;
        r.unit = unit;
        r.order = count;
        return r;
    }

    void better(Raw& r, const string& label) {
        double s = 0;
        string n = normal(label), t = matchRow(n, r.ctx, partId(r.part), &s);
        if (t.empty() || s <= r.score) return;
        r.f.target = t;
        r.f.label = label;
        r.normal = n;
        r.score = s;
    }

    void ledger(const Line& l, const string& text, size_t from, bool bold) {
        if (text.empty() || from >= l.toks.size()) return;
        string n = normal(text);
        if (n == "total" || starts(n, "grand total")) for (size_t i = from + 1; i < l.toks.size(); i++) if (l.toks[i].number && dr >= 0 && std::fabs(l.toks[i].right - dr) <= std::fabs(cr - dr) * 0.6) tbTotal = *l.toks[i].number;
        if (n == "total" || starts(n, "grand total") || starts(n, "particulars") || starts(n, "sub total")) return;
        Ledger g;
        g.name = text;
        g.indent = l.toks[from].left;
        g.bold = bold;
        for (size_t i = from + 1; i < l.toks.size(); i++) {
            const Tok& t = l.toks[i];
            if (!t.number) continue;
            Dec v = *t.number;
            string s = lower(t.text);
            bool isDr = ends(s, "dr") || ends(s, "dr."), isCr = ends(s, "cr") || ends(s, "cr.");
            if (sided) {
                if (!isDr && !isCr && v != 0) continue;
                Dec w = isDr ? -v : v;
                if (cy < 0 || py < 0) g.cy = w; // the last column is the closing balance
                else if (std::fabs(t.right - cy) <= std::fabs(t.right - py)) g.cy = w;
                else g.py = w;
                continue;
            }
            double best = 1e9;
            int which = 0;
            const double at[4] = { dr, cr, dr2, cr2 };
            for (int k = 0; k < 4; k++) if (at[k] >= 0 && std::fabs(t.right - at[k]) < best) { best = std::fabs(t.right - at[k]); which = k; }
            if (best > std::fabs(cr - dr) * 0.6 + 0.01) continue;
            Dec w = isDr ? -v : isCr ? v : which % 2 == 0 ? -v : v;
            optional<Dec>& to = which < 2 ? g.cy : g.py;
            to = to.value_or(0) + w;
        }
        if (g.cy || g.py) tb.push_back(g);
    }
    vector<Ledger> tb;
    Dec tbTotal = 0; // the debit column
};

/// Items of a note without its subtotals, when they add up to the figure in the statement.
struct Items { vector<const Raw*> list; bool exact = false; };

Items itemsOf(const vector<Raw>& raws, const string& note, const Found& total) {
    Items r;
    Dec sumA = 0, sumB = 0;
    bool closed = false;
    for (const Raw& x : raws) {
        if (x.part != Notes || x.note != note || closed) continue;
        if (!x.f.cy && !x.f.py) continue;
        Dec a = x.f.cy.value_or(0), b = x.f.py.value_or(0);
        if (x.total || (r.list.size() > 1 && a == sumA && b == sumB)) { if (sumA == total.cy.value_or(0) && sumB == total.py.value_or(0)) closed = true; continue; }
        sumA += a;
        sumB += b;
        r.list.push_back(&x);
        if (sumA == total.cy.value_or(0) && sumB == total.py.value_or(0) && sumA != 0) closed = true;
    }
    r.exact = !r.list.empty() && sumA == total.cy.value_or(0) && sumB == total.py.value_or(0);
    return r;
}

/// The own line of the form for something that accounts show inside a larger head.
string insideOf(const string& head, const string& n, const string& under) {
    string both = under + " " + n;
    if (head == "pl.other_exp" || head == "pl.employee") {
        if ((has(n, "director") || has(n, "managerial")) && anyOf(n, { "remuneration", "salary", "sitting" })) return "pl.mgr_rem";
        if (head == "pl.employee") return "";
        if (has(n, "internal audit") || has(n, "secretarial audit") || has(n, "stock audit")) return "";
        if (anyOf(n, { "audit", "auditor" })) return "pl.audit_fee";
        if (has(under, "auditor") && anyOf(n, { "as auditor", "tax", "certification", "other service", "company law", "reimbursement", "gst" })) return "pl.audit_fee";
        if (starts(n, "insurance") || ends(n, "insurance") || has(n, "insurance premium") || has(n, "insurance expense")) return "pl.insurance";
        if (anyOf(n, { "electricity", "power and fuel", "power charges", "power fuel", "electric charges" })) return "pl.power";
    }
    if (head == "pl.other_inc") {
        if (has(n, "dividend")) return "pl.oi_div";
        if (has(n, "interest")) return "pl.oi_int";
        if (anyOf(n, { "sale of investment", "sale of mutual", "sale of share", "redemption of" }) && !has(n, "fixed asset")) return "pl.oi_inv";
        return "pl.oi_oth";
    }
    if (head == "pl.revenue") {
        bool export_ = has(both, "export") || has(both, "overseas"), service = anyOf(n, { "service", "consult", "commission", "job work", "fee", "software", "maintenance", "labour" });
        bool made = has(n, "manufactured") || has(n, "finished goods"), traded = has(n, "trade") || has(n, "trading");
        if (service) return export_ ? "pl.e_service" : "pl.d_service";
        if (made) return export_ ? "pl.e_made" : "pl.d_made";
        if (traded) return export_ ? "pl.e_traded" : "pl.d_traded";
        return export_ ? "?e" : "?d";
    }
    if (head == "bs.receivables") {
        if (has(n, "undisputed") || has(n, "month")) return "";
        if (anyOf(n, { "provision", "allowance" })) return "be.prov";
        if (has(n, "doubtful") || has(n, "credit impaired")) return "be.doubtful";
        if (has(n, "unsecured") || has(both, "unsecured")) return "be.unsecured";
        if (has(n, "secured")) return "be.secured";
    }
    if (head == "bs.lt_borrow" || head == "bs.st_borrow") {
        bool lt = head == "bs.lt_borrow";
        if (!has(both, "unsecured") && has(both, "secured")) return "p.secured";
        if (anyOf(both, { "director", "related part", "shareholder", "member", "relative", "holding company", "promoter" })) return lt ? "ba.related" : "bb.related";
        if (!has(both, "unsecured")) return "";
        if (has(both, "deposit")) return lt ? "ba.deposits" : "bb.deposits";
        if (has(both, "debenture") || has(both, "bond")) return lt ? "ba.bonds" : "bb.others";
        if (has(n, "bank") && !has(n, "other than")) return lt ? "ba.tl_bank" : "bb.bank";
        if (has(n, "financial institution") || has(n, "nbfc") || has(n, "finance")) return lt ? "ba.tl_other" : "bb.other";
        return lt ? "ba.other" : "bb.others";
    }
    return "";
}

string shortLabel(const string& key) { const Row* r = Form::get().row(key); return r ? lower(r->label) : key; }

struct Builder {
    FoundSet& set;
    vector<Raw>& raws;
    std::map<string, size_t> at; // target -> place in set.rows
    Builder(FoundSet& s, vector<Raw>& r) : set(s), raws(r) {}

    const Found* found(const string& key) const { auto i = at.find(key); return i == at.end() ? nullptr : &set.rows[i->second]; }
    Found* add(Found f) {
        set.rows.push_back(std::move(f));
        const string& t = set.rows.back().target;
        if (!t.empty() && !at.count(t)) at[t] = set.rows.size() - 1;
        return &set.rows.back();
    }

    /// Sum of what was found for a total of the form. Nothing when a needed part is missing.
    optional<Dec> sum(const string& key, bool last) const {
        const Row* r = Form::get().row(key);
        if (!r->isTotal()) {
            Dec v = 0;
            bool any = false;
            for (const Found& f : set.rows) if (f.target == key) { any = true; v += (last ? f.py : f.cy).value_or(0); }
            return any ? optional<Dec>(v) : optional<Dec>();
        }
        Dec v = 0;
        bool any = false;
        for (auto& p : r->sum) if (auto x = sum(p.second, last)) { any = true; v += p.first * *x; }
        return any ? optional<Dec>(v) : optional<Dec>();
    }
    bool same(const string& key) const {
        const Found* f = found(key);
        if (!f) return false;
        auto a = sum(key, false), b = sum(key, true);
        return std::llabs(a.value_or(0) - f->cy.value_or(0)) <= 2 * One && (!f->py || std::llabs(b.value_or(0) - *f->py) <= 2 * One);
    }

    void run() {
        const Form& form = Form::get();
        // The statement itself comes first, then notes. A cash flow statement repeats figures and is not used.
        auto rank = [](const Raw& r) {
            if (r.f.target.empty()) return 0;
            string id = r.f.target.substr(0, r.f.target.find('.'));
            if (r.part == BS || r.part == PL) return id == partId(r.part) ? 3 : 0;
            return r.part == None ? 2 : 0;
        };
        std::map<string, std::pair<int, size_t>> best;
        for (size_t i = 0; i < raws.size(); i++) {
            int k = rank(raws[i]);
            if (!k) continue;
            // A label without figures only counts when nothing better is there.
            if (!raws[i].f.cy && !raws[i].f.py) k = 1;
            auto& b = best[raws[i].f.target];
            if (k > b.first || (k == b.first && raws[i].score > raws[b.second].score + 0.05)) b = { k, i };
        }
        vector<size_t> loose;
        for (size_t i = 0; i < raws.size(); i++) {
            Raw& r = raws[i];
            if (rank(r) && best[r.f.target].second == i) { add(r.f); continue; }
            Found f = r.f;
            bool twice = !f.target.empty() && rank(r) > 0;
            f.target.clear();
            f.hint = twice ? "Already found on another line" : f.hint;
            f.minor = twice || r.part == Notes || r.part == Flow || r.total;
            if (r.part == Notes && !r.note.empty()) f.group = form.row(r.note)->label;
            if (!f.cy && !f.py) continue;
            set.rows.push_back(f);
            if (!f.minor) loose.push_back(set.rows.size() - 1);
            looseCtx.push_back({ set.rows.size() - 1, r.ctx });
        }
        notes();
        halves();
        tie(loose);
        check();
    }
    vector<std::pair<size_t, string>> looseCtx;

    void hide(const Raw& r) { // the line now stands in the list under its own head
        for (Found& f : set.rows) if (f.target.empty() && f.label == r.f.label && f.where == r.f.where && f.cy == r.f.cy && f.py == r.f.py) { f.minor = true; f.hint = "Used above"; }
    }

    void notes() {
        const Form& form = Form::get();
        auto put = [&](const string& target, const string& note, vector<const Raw*> list, const string& hint) {
            Found f;
            f.target = target;
            f.group = form.row(note)->label;
            f.hint = hint;
            for (const Raw* r : list) {
                if (f.label.size() < 60) f.label += (f.label.empty() ? "" : ", ") + r->f.label;
                f.where = r->f.where;
                f.scanned = r->f.scanned;
                if (r->f.cy) f.cy = f.cy.value_or(0) + *r->f.cy;
                if (r->f.py) f.py = f.py.value_or(0) + *r->f.py;
                hide(*r);
            }
            add(f);
        };
        // Costs that the form wants on a line of their own
        for (const char* head : { "pl.other_exp", "pl.employee" }) {
            if (!found(head)) continue;
            Items items = itemsOf(raws, head, *found(head));
            std::map<string, vector<const Raw*>> own;
            for (const Raw* r : items.list) { string t = insideOf(head, r->normal, r->under); if (!t.empty() && !found(t)) own[t].push_back(r); }
            string names;
            Dec a = 0, b = 0;
            for (auto& o : own) {
                put(o.first, head, o.second, items.exact ? "From the notes" : "From the notes. Compare it, because the note does not add up to the statement.");
                names += (names.empty() ? "" : ", ") + shortLabel(o.first);
                for (const Raw* r : o.second) { a += r->f.cy.value_or(0); b += r->f.py.value_or(0); }
            }
            if (!own.empty()) {
                Found& f = set.rows[at[head]];
                f.hint = "The document has " + num::show(f.cy.value_or(0)) + ". Taken out, because the form has lines for them: " + names;
                if (f.cy) f.cy = *f.cy - a;
                if (f.py) f.py = *f.py - b;
            }
            if (string(head) == "pl.other_exp") for (const Raw* r : items.list) {
                if (!found("q.rent") && (starts(r->normal, "rent") || ends(r->normal, " rent")) && !has(r->normal, "rate")) put("q.rent", head, { r }, "Also stays in other expenses");
                if (!found("q.stores") && (has(r->normal, "stores and spare") || has(r->normal, "consumption of stores"))) put("q.stores", head, { r }, "Also stays in other expenses");
            }
        }
        // Totals of the statement that the form splits
        for (const char* head : { "pl.other_inc", "pl.revenue" }) {
            const Found* f = found(head);
            if (!f || partsFound(head)) continue;
            Items items = itemsOf(raws, head, *f);
            if (!items.exact) continue;
            std::map<string, vector<const Raw*>> own;
            for (const Raw* r : items.list) { string t = insideOf(head, r->normal, r->under); if (t[0] == '?') t = goods(t == "?e"); own[t].push_back(r); }
            for (auto& o : own) put(o.first, head, o.second, "From the notes");
        }
        // Break-ups
        for (const char* head : { "bs.receivables", "bs.lt_borrow", "bs.st_borrow" }) {
            const Found* f = found(head);
            if (!f || (f->cy.value_or(0) == 0 && f->py.value_or(0) == 0)) continue;
            Items items = itemsOf(raws, head, *f);
            if (!items.exact) continue;
            std::map<string, vector<const Raw*>> own;
            bool all = true;
            for (const Raw* r : items.list) { string t = insideOf(head, r->normal, r->under); if (t.empty()) all = false; own[t].push_back(r); }
            if (!all) continue;
            for (auto& o : own) {
                if (o.first == "p.secured" && found("p.secured")) { Found& s = set.rows[at["p.secured"]]; for (const Raw* r : o.second) s.cy = s.cy.value_or(0) + r->f.cy.value_or(0); continue; }
                put(o.first, head, o.second, "From the notes");
            }
        }
        // Authorised capital, face value and number of shares
        for (const Raw& r : raws) {
            if (r.note != "bs.share_capital" || r.part != Notes) continue;
            string both = r.under + " " + r.normal;
            if ((has(both, "authorised") || has(both, "authorized")) && has(both, "share") && r.f.cy && !fact("co.auth_capital")) set.facts.push_back({ "co.auth_capital", num::raw(*r.f.cy * r.unit), r.f.where, "", r.f.scanned, true });
        }
    }
    bool fact(const string& key) const { for (const Fact& f : set.facts) if (f.key == key) return true; return false; }

    bool partsFound(const string& total) const {
        for (auto& p : Form::get().row(total)->sum) if (auto v = sum(p.second, false)) if (*v != 0) return true;
        return false;
    }
    string goods(bool out) const {
        bool made = found("pl.materials") && (found("pl.materials")->cy.value_or(0) != 0 || found("pl.materials")->py.value_or(0) != 0);
        bool traded = found("pl.purchases") && (found("pl.purchases")->cy.value_or(0) != 0 || found("pl.purchases")->py.value_or(0) != 0);
        string kind = made ? "made" : traded ? "traded" : "service";
        return (out ? "pl.e_" : "pl.d_") + kind;
    }

    /// The document has one figure where the form wants it split and nothing tells how.
    void halves() {
        auto move = [&](const string& total, const string& to, const string& hint) {
            const Found* f = found(total);
            if (!f || partsFound(total)) return;
            Found g = *f;
            set.rows[at[total]].minor = true; // stays to compare
            g.target = to;
            g.hint = hint;
            add(g);
        };
        string kind = goods(false);
        move("pl.revenue", kind, kind == "pl.d_made" ? "Taken as goods made, because there is a cost of materials. Change it if some is traded, a service or export." : kind == "pl.d_traded" ? "Taken as goods traded, because there are purchases. Change it if some is made, a service or export." : "Taken as services, because there are no purchases. Change it if goods were sold or exported.");
        move("pl.other_inc", "pl.oi_oth", "Split it if it holds interest, dividend or gains on investments.");
        move("pl.chg", kind == "pl.d_made" ? "pl.chg_fg" : "pl.chg_sit", "Split it if it holds more than one kind of stock.");
        move("bs.trade_pay", "bs.tp_other", "Taken as creditors other than micro and small enterprises.");
    }

    /// Lines that the form does not have go to the "other" head when only then the total comes out right.
    void tie(const vector<size_t>& loose) {
        struct Rule { const char* total; std::map<string, string> heads; };
        static const Rule rules[] = {
            { "bs.total_el", { { "eq", "bs.reserves" }, { "ncl", "bs.other_ltl" }, { "cl", "bs.other_cl" } } },
            { "bs.total_a", { { "nca", "bs.other_nca" }, { "ca", "bs.other_ca" } } },
            { "pl.income", { { "inc", "pl.oi_oth" } } }, { "pl.expenses", { { "exp", "pl.other_exp" } } }
        };
        for (const Rule& rule : rules) {
            const Found* total = found(rule.total);
            if (!total || same(rule.total)) continue;
            vector<std::pair<size_t, string>> use;
            Dec a = sum(rule.total, false).value_or(0), b = sum(rule.total, true).value_or(0);
            for (size_t i : loose) for (auto& c : looseCtx) if (c.first == i) { auto h = rule.heads.find(c.second); if (h != rule.heads.end()) { use.emplace_back(i, h->second); a += set.rows[i].cy.value_or(0); b += set.rows[i].py.value_or(0); } }
            if (use.empty() || std::llabs(a - total->cy.value_or(0)) > 2 * One || (total->py && std::llabs(b - *total->py) > 2 * One)) continue;
            for (auto& u : use) { set.rows[u.first].target = u.second; set.rows[u.first].hint = "The form has no line for this. With it, the total agrees."; }
        }
    }

    void check() {
        const Form& form = Form::get();
        bool any = false, wrong = false;
        for (const char* key : { "bs.total_el", "bs.total_a", "pl.income", "pl.expenses", "pl.profit" }) {
            const Found* f = found(key);
            if (!f || !sum(key, false)) continue;
            if (same(key)) { any = true; continue; }
            wrong = true;
            set.notes.push_back(form.row(key)->label + ": the document shows " + num::show(f->cy.value_or(0)) + (f->py ? " and " + num::show(*f->py) : "") + ", but the lines found add up to " + num::show(sum(key, false).value_or(0)) + (f->py ? " and " + num::show(sum(key, true).value_or(0)) : "") + ".");
        }
        set.agrees = any && !wrong;
        for (Found& f : set.rows) if (!f.target.empty() && form.row(f.target)->isTotal()) { f.minor = true; if (f.hint.empty()) f.hint = "Kept to compare with the total of the form"; }
    }
};

} // namespace

void shareFacts(const vector<Line>& lines, FoundSet& set, bool scanned);

FoundSet fromLines(const vector<Line>& lines, const string& source, bool scanned) {
    FoundSet set;
    set.source = source;
    Reader read(set, scanned);
    // Every sheet of a workbook starts afresh. Pages of a document go on.
    bool pages = !lines.empty() && starts(lines[0].where, "Page ");
    std::map<int64_t, int> unitBy; // units of the statements themselves come first
    int64_t firstUnit = 1, reportUnit = 1;
    for (size_t i = 0; i < lines.size();) {
        size_t e = i;
        while (e < lines.size() && lines[e].page == lines[i].page) e++;
        read.headed = false;
        read.pending.clear();
        if (!pages) {
            read.cy = read.py = read.noteX = read.dr = read.cr = read.dr2 = read.cr2 = read.middle = -1;
            read.part = None;
            read.ctx.clear();
            read.note.clear();
            read.unit = 1;
            read.unitSaid = false;
            string name = " " + normal(lines[i].where) + " ";
            if (has(name, " bs ") || has(name, "balance sheet")) read.part = BS;
            else if (has(name, " pl ") || has(name, " p and l ") || has(name, "profit")) read.part = PL;
            else if (has(name, "cash flow") || has(name, " cfs ") || has(name, " cf ")) read.part = Flow;
            else if (has(name, "note") || has(name, "schedule")) read.part = Notes;
        }
        // Amounts with Dr or Cr behind them are ledger balances.
        int withSide = 0, amounts = 0;
        for (size_t k = i; k < e; k++) for (const Tok& t : lines[k].toks) if (t.number && t.text.size() > 3) { amounts++; string s = lower(t.text); withSide += ends(s, "dr") || ends(s, "cr") || ends(s, "dr.") || ends(s, "cr."); }
        read.sided = withSide >= 3 && withSide * 2 > amounts;
        read.count += 10;
        // Without headings the last two columns of figures are the two years.
        bool heads = false;
        for (size_t k = i; k < e && !heads; k++) { Reader probe(set, scanned); probe.part = read.part; probe.columns(lines[k]); heads = probe.cy >= 0 || probe.dr >= 0 || probe.middle >= 0; }
        if (!heads && !(pages && read.cy >= 0)) {
            vector<double> a, b, one;
            for (size_t k = i; k < e; k++) {
                vector<double> x;
                for (const Tok& t : lines[k].toks) if (t.number && !smallInt(t) && !isNumbering(t.text)) x.push_back(t.right);
                if (x.size() >= 2) { a.push_back(x[x.size() - 2]); b.push_back(x.back()); }
                if (x.size() == 1) one.push_back(x[0]);
            }
            if (!a.empty() && a.size() * 3 > one.size()) { read.cy = median(a); read.py = median(b); }
            else if (!one.empty()) { read.cy = median(one); read.py = -1; }
        }
        for (size_t k = i; k < e; k++) {
            read.line(lines[k]);
            if (!read.unitSaid) continue;
            if (read.part == BS || read.part == PL) unitBy[read.unit]++;
            int64_t& first = read.part == None ? reportUnit : firstUnit;
            if (first == 1) first = read.unit;
        }
        if (!pages) read.closeAccount();
        i = e;
    }
    read.closeAccount();
    set.unit = firstUnit;
    int most = 0;
    for (auto& u : unitBy) if (u.second > most) { most = u.second; set.unit = u.first; }
    bool statements = false;
    for (const Raw& r : read.raws) statements |= r.part == BS || r.part == PL;
    if (!statements && set.unit == 1) set.unit = reportUnit;
    if (statements && unitBy.empty() && set.unit == 1 && reportUnit != 1) set.notes.push_back("The report has figures in " + unitName(reportUnit) + ", but the statements do not say what unit they use. They were taken as full rupees.");
    read.raws.erase(std::remove_if(read.raws.begin(), read.raws.end(), [&](const Raw& r) { return r.part == None && r.unit != set.unit; }), read.raws.end());
    int top = 0;
    for (auto& d : read.days) if (d.second > top || (d.second == top && set.to && dates::fromDays(d.first) > *set.to)) { top = d.second; set.to = dates::fromDays(d.first); }

    // "1-Apr-25 to 31-Mar-26" or "as at 31 March 2026" over accounts without column headings
    if (!set.to) for (const Line& l : lines) {
        string t = lower(l.text());
        vector<Date> d = dates::find(t);
        if (d.empty() || t.size() > 200) continue;
        bool period = d.size() == 2 && dates::days(d[1]) > dates::days(d[0]) && dates::days(d[1]) - dates::days(d[0]) < 550 && has(t, "to");
        bool day = d.size() == 1 && anyOf(t, { "as at", "as on", "ended", "ending" });
        if (period || day) { set.to = d.back(); break; }
    }
    Dec debit = 0;
    for (const Ledger& l : read.tb) if (l.cy.value_or(0) < 0) debit -= *l.cy;
    vector<Ledger> ledgers = onlyLedgers(read.tb, read.tbTotal != 0 && debit == read.tbTotal);
    bool balance = !read.tb.empty();
    ledgers.insert(ledgers.end(), read.ledgers.begin(), read.ledgers.end());
    if (!ledgers.empty()) {
        addLedgers(set, ledgers);
        set.kind = balance ? "Trial balance" : "Balance sheet or profit and loss account with two sides";
        set.addProfit = balance;
        read.raws.clear();
    } else {
        Builder(set, read.raws).run();
        shareFacts(lines, set, scanned);
        bool bs = false, pl = false;
        for (const Found& f : set.rows) { bs |= starts(f.target, "bs."); pl |= starts(f.target, "pl."); }
        set.kind = bs && pl ? "Balance sheet and profit and loss account" : bs ? "Balance sheet" : pl ? "Profit and loss account" : "";
    }
    readFacts(lines, set, scanned);
    if (scanned) set.notes.insert(set.notes.begin(), "These figures were read from a picture. Compare each one with the document.");
    if (set.unit > 100) set.notes.push_back("The document is rounded, so the figures are not exact rupees. MCA asks for exact rupees: use the accounts in full rupees if you can.");
    return set;
}

/// Number and face value of the shares, from the note on share capital.
void shareFacts(const vector<Line>& lines, FoundSet& set, bool scanned) {
    Dec face = 0;
    optional<Dec> openShares, openAmount, issued;
    string where;
    bool preference = false;
    for (const Line& l : lines) {
        string s = lower(l.text()), n = normal(s);
        if (has(s, "preference")) preference = true;
        size_t each = s.find("each");
        if (!face && each != string::npos && has(s, "share") && !has(s, "preference")) {
            size_t of = s.rfind("of ", each);
            string digits;
            if (of != string::npos) for (size_t i = of; i < each; i++) { if (isDigit(s[i])) digits += s[i]; else if (!digits.empty()) break; }
            int v = atoi(digits.c_str());
            if (v > 0 && v <= 10000) face = v;
        }
        vector<Dec> v;
        for (const Tok& t : l.toks) if (t.number && !isNumbering(t.text)) v.push_back(*t.number);
        bool start = has(n, "at the beginning of the") || has(n, "outstanding at the beginning") || has(n, "at beginning of the") || starts(n, "opening balance") || starts(n, "opening number of shares");
        if (has(s, "share") || start) where = l.where;
        if (face && start && !openShares && !v.empty() && v[0] % One == 0) { openShares = v[0]; if (v.size() >= 2 && std::llabs(v[1] * set.unit - v[0] * face) < One * set.unit) openAmount = v[0] * face; }
        if (openShares && !issued && (has(n, "issued during the") || has(n, "allotted during the") || starts(n, "add issued")) && !v.empty()) issued = v[0];
    }
    const Found* capital = nullptr;
    for (const Found& f : set.rows) if (f.target == "bs.share_capital") capital = &f;
    if (!face || preference || !capital || !capital->py) return;
    Dec paid = *capital->py * set.unit;
    bool agrees = openShares && *openShares * face == paid;
    if (!agrees) { if (openShares || paid % (face * One) != 0) return; openShares = paid / face; }
    string hint = agrees ? "" : "Last year's share capital divided by Rs. " + std::to_string(face) + " a share";
    set.facts.push_back({ "eq.open.shares", num::raw(*openShares), where, hint, scanned, true });
    set.facts.push_back({ "eq.open.nominal", num::raw(paid), where, hint, scanned, true });
    set.facts.push_back({ "eq.open.paid", num::raw(paid), where, hint, scanned, true });
    if (issued && *issued > 0) set.notes.push_back("Shares were issued during the year (" + num::show(*issued) + "). Enter under Share capital how they were issued.");
}

void withoutRepeats(vector<FoundSet>& sets) {
    std::map<string, string> taken;
    for (FoundSet& s : sets) {
        std::set<string> own;
        for (Found& f : s.rows) {
            if (f.target.empty()) continue;
            auto t = taken.find(f.target);
            if (t != taken.end()) { f.hint = "Already taken from " + t->second; f.target.clear(); f.minor = true; }
            else own.insert(f.target);
        }
        for (Fact& f : s.facts) if (taken.count(f.key)) { f.use = false; f.hint = "Already taken from " + taken[f.key]; } else own.insert(f.key);
        for (const string& k : own) taken[k] = s.source;
    }
}

Applied apply(const FoundSet& set, Filing& f, bool replace) {
    Applied done;
    const Form& form = Form::get();
    optional<Date> to = f.date("fy.to"), from = f.date("fy.from");
    if (set.to && to && *set.to != *to) {
        if (from && *set.to == dates::addDays(*from, -1)) done.lastYear = true;
        else done.notes.push_back(set.source + " is for the year ended " + dates::show(*set.to) + ", but this filing is for the year ended " + dates::show(*to) + ".");
    }
    auto put = [&](const string& key, const string& value, const string& source, bool scanned) {
        if (!replace && !f.get(key).empty()) return false;
        f.set(key, value, source);
        f.unconfirmed.erase(key);
        if (scanned) f.unconfirmed.insert(key);
        return true;
    };
    if (set.filed && done.lastYear) {
        Filing old;
        for (const Fact& x : set.facts) if (x.use) old.set(x.key, x.value, set.source);
        Filing next = old.nextYear();
        for (auto& v : next.values) {
            if (starts(v.first, "fy.")) continue;
            bool number = has(v.first, ".py") || starts(v.first, "eq.") || starts(v.first, "pr.");
            // Details of the company can have changed since, so what is there stays.
            if (!number && !f.get(v.first).empty()) continue;
            if (put(v.first, v.second, set.source + " (last year's form)", false)) (number ? done.figures : done.details)++;
        }
        return done;
    }
    Dec profit = 0, profitLast = 0;
    std::map<string, vector<const Found*>> by;
    for (const Found& r : set.rows) if (!r.target.empty()) by[r.target].push_back(&r);
    Found inventory, change;
    if (set.asksStock && set.stock) {
        inventory.label = change.label = "closing stock";
        inventory.credit = change.credit = inventory.plain = change.plain = true;
        inventory.cy = -*set.stock;
        change.cy = *set.stock;
        by["bs.inventory"].push_back(&inventory);
        by["pl.chg_sit"].push_back(&change);
    }
    std::map<string, vector<const Found*>> extra;
    for (auto& g : by) {
        const Row* row = form.row(g.first);
        if (!row) continue;
        for (const Col& col : row->cols) {
            if (!col.number()) continue;
            bool last = col.suffix == "py";
            if (last && done.lastYear) continue;
            Dec sum = 0;
            bool any = false, scanned = false;
            string labels;
            int64_t unit = col.type == "amt" ? set.unit : 1;
            int named = 0;
            for (const Found* r : g.second) {
                const optional<Dec>& v = last ? r->py : r->cy;
                if (!v) continue;
                any = true;
                scanned |= r->scanned;
                sum += (r->credit && row->nature == "dr" ? -*v : *v) * (r->plain ? 1 : unit);
                if (named++ < 6 && !has(labels, r->label)) labels += (labels.empty() ? "" : ", ") + r->label;
            }
            if (!any) continue;
            if (set.addProfit && starts(g.first, "pl.") && !row->isTotal() && col.type == "amt") (last ? profitLast : profit) += row->nature == "dr" ? -sum : sum;
            if (done.lastYear && !row->isYear()) continue;
            string key = done.lastYear && row->isYear() ? row->key + ".py" : row->cellKey(col);
            if (row->isTotal()) { f.stated[key] = num::raw(sum); continue; }
            if (put(key, num::raw(sum), set.source + ": " + labels, scanned)) done.figures++;
        }
    }
    // A trial balance shows reserves before this year's profit.
    if (set.addProfit) for (int last = 0; last < 2; last++) {
        Dec p = last ? profitLast : profit;
        if (p == 0 || (last && done.lastYear)) continue;
        string key = string("bs.reserves.") + (last || done.lastYear ? "py" : "cy");
        Dec before = by.count("bs.reserves") ? f.zero(key) : 0;
        if (put(key, num::raw(before + p), set.source + ": reserves with the profit or loss worked out from the ledgers", false)) if (!by.count("bs.reserves")) done.figures++;
    }
    for (const Fact& x : set.facts) {
        if (!x.use || x.value.empty()) continue;
        const Col* c = nullptr;
        if (!form.find(x.key, &c)) continue;
        if (done.lastYear && (starts(x.key, "fy.") || c->type == "date" || starts(x.key, "eq.") || starts(x.key, "agm."))) continue;
        if (put(x.key, x.value, set.source + (x.where.empty() ? "" : ", " + x.where), x.scanned)) done.details++;
    }
    return done;
}

} // namespace aoc
