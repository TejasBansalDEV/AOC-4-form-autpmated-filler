// Company details, signatures and dates in accounts and reports.
#include "extract.h"
#include "../core/check.h"

#include <algorithm>
#include <cmath>
#include <cstring>

namespace aoc {

static bool any(string_view s, std::initializer_list<const char*> words) { for (const char* w : words) if (has(s, w)) return true; return false; }

static int digitsAt(const string& s, size_t i) { size_t e = i; while (e < s.size() && isDigit(s[e])) e++; return (int)(e - i); }

/// Digits that follow a word such as "DIN" within a few signs
static string numberAfter(const string& s, size_t at, int least, int most) {
    for (size_t i = at; i < s.size() && i < at + 24; i++) {
        if (!isDigit(s[i])) { if (isAlpha(s[i]) && i > at + 14) break; continue; }
        int n = digitsAt(s, i);
        if (n >= least && n <= most) return s.substr(i, n);
        return "";
    }
    return "";
}

static bool isName(const string& s) {
    int words = 0;
    for (const string& w : split(squeeze(s), ' ')) if (!w.empty()) words++;
    if (words < 1 || words > 6 || s.size() < 4 || s.size() > 60) return false;
    for (char c : s) if (!isAlpha(c) && !isSpace(c) && c != '.' && c != '\'' && c != '(' && c != ')' && (unsigned char)c < 0x80) return false;
    string n = normal(s);
    return !any(n, { "director", "secretary", "chartered", "accountant", "partner", "proprietor", "auditor", "for and on", "behalf", "board", "place", "date", "limited", "ltd", "signatur", "chief", "officer", "manager", "sd", "din", "report", "statement", "note", "total", "firm", "member" }) && n.size() >= 4;
}

static string roleOf(const string& s) {
    string n = normal(s);
    if (n.size() > 40) return "";
    if (any(n, { "managing director" })) return "Managing Director";
    if (any(n, { "whole time director", "wholetime director" })) return "Whole-time Director";
    if (any(n, { "director" }) && !any(n, { "directors", "report", "board" })) return "Director";
    if (any(n, { "company secretary" })) return "Company Secretary";
    if (any(n, { "chief financial officer" }) || n == "cfo") return "CFO";
    if (any(n, { "chief executive officer" }) || n == "ceo") return "CEO";
    return "";
}

void readFacts(const vector<Line>& lines, FoundSet& set, bool scanned) {
    auto known = [&](const string& key) { for (const Fact& f : set.facts) if (f.key == key) return true; return false; };
    auto put = [&](const string& key, const string& value, const Line& l, const string& hint = "") { if (!value.empty() && !known(key)) set.facts.push_back({ key, squeeze(value), l.where, hint, scanned, true }); };
    int people = 0;
    std::set<string> dins;
    std::map<string, int> names;
    string firstName;
    const Line* nameLine = nullptr;
    bool notice = false, boardReport = false;
    for (size_t i = 0; i < lines.size(); i++) {
        const Line& l = lines[i];
        string s = l.text(), low = lower(s), up = upper(s);
        if (up.size() >= 21) for (size_t k = 0; k + 21 <= up.size(); k++) {
            if ((up[k] != 'U' && up[k] != 'L') || (k > 0 && isAlnum(up[k - 1])) || (k + 21 < up.size() && isAlnum(up[k + 21]))) continue;
            string cin = up.substr(k, 21);
            if (check::validCin(cin)) put("co.cin", cin, l);
        }
        size_t at = s.find('@');
        if (at != string::npos && any(low, { "mail" })) {
            size_t a = at, e = at + 1;
            while (a > 0 && (isAlnum(s[a - 1]) || strchr("._-+", s[a - 1]))) a--;
            while (e < s.size() && (isAlnum(s[e]) || strchr("._-", s[e]))) e++;
            string mail = s.substr(a, e - a);
            while (!mail.empty() && mail.back() == '.') mail.pop_back();
            if (mail.find('.', at - a) != string::npos) put("co.email", mail, l);
        }
        // The name stands at the top of every statement.
        string n = normal(s);
        for (const Tok& t : l.toks) {
            string name = squeeze(t.text), nn = lower(name);
            size_t cut = nn.find("(cin");
            if (cut == string::npos) cut = nn.find(" cin");
            if (cut != string::npos) { name = trim(name.substr(0, cut)); nn = lower(name); }
            while (!name.empty() && strchr(",.;:-", name.back())) name.pop_back(), nn = lower(name);
            if (name.size() < 80 && (ends(nn, " limited") || ends(nn, " ltd") || ends(nn, "(opc) pvt ltd")) && !any(nn, { "bank", "for and on", "behalf of", "for ", "members of", "loan", "shares", "invest", "m/s", " of " }) && l.toks.size() <= 3 && !t.number) { names[upper(name)]++; if (!nameLine) { nameLine = &l; firstName = name; } }
        }
        if (has(n, "notice") && has(n, "general meeting")) notice = true;
        if (starts(n, "independent auditor") || starts(n, "balance sheet as")) boardReport = false;
        if (starts(n, "board s report") || starts(n, "directors report") || starts(n, "director s report") || starts(n, "boards report")) boardReport = true;
        if (notice && has(low, "annual general meeting") && any(low, { "held on", "will be held", "to be held" })) {
            string more = s;
            for (size_t k = i + 1; k < lines.size() && k < i + 3; k++) more += " " + lines[k].text();
            for (const Date& d : dates::find(more)) if (!set.to || (d > *set.to && dates::days(d) - dates::days(*set.to) < 500)) { put("agm.date", dates::show(d), l); put("agm.held", "Yes", l); break; }
        }
        // Signatures of directors: the name stands above or beside the DIN.
        for (size_t k = 0; k < l.toks.size(); k++) {
            const string& t = l.toks[k].text;
            string tl = lower(t);
            for (size_t p = tl.find("din"); p != string::npos; p = tl.find("din", p + 3)) {
                if ((p > 0 && isAlpha(tl[p - 1])) || (p + 3 < tl.size() && isAlpha(tl[p + 3]))) continue;
                string din = numberAfter(t, p + 3, 7, 8);
                if (din.empty() && k + 1 < l.toks.size()) din = numberAfter(l.toks[k + 1].text, 0, 7, 8);
                if (din.empty()) continue;
                if (din.size() == 7) din = "0" + din;
                if (!check::validDin(din) || dins.count(din) || people >= 5) continue;
                string name, role;
                double x = l.toks[k].mid(), reach = l.toks[k].left == l.toks[k].right ? 0.6 : std::max(60.0, (l.toks[k].right - l.toks[k].left) * 0.8);
                string front = trim(t.substr(0, p));
                while (!front.empty() && strchr("(-:,", front.back())) front = trim(front.substr(0, front.size() - 1));
                if (isName(front)) name = front;
                for (int step : { -1, -2, -3, -4, 1, 2 }) {
                    size_t j = i + (size_t)step;
                    if (j >= lines.size() || lines[j].page != l.page) continue;
                    const Tok* near = nullptr;
                    for (const Tok& o : lines[j].toks) if (std::fabs(o.mid() - x) < reach && (!near || std::fabs(o.mid() - x) < std::fabs(near->mid() - x))) near = &o;
                    if (!near) continue;
                    if (role.empty()) role = roleOf(near->text);
                    if (name.empty() && step < 0 && isName(near->text)) name = near->text;
                }
                dins.insert(din);
                people++;
                string row = "sign." + std::to_string(people) + ".";
                put(row + "id", din, l);
                put(row + "name", name, l);
                put(row + "role", role.empty() ? "Director" : role, l);
            }
        }
        // The auditor
        if (any(low, { "frn", "firm reg", "firm's reg", "firm\xE2\x80\x99s reg", "registration no", "firm no", "reg. no" })) {
            for (size_t k = 0; k + 7 <= up.size(); k++) {
                if ((k > 0 && isAlnum(up[k - 1])) || digitsAt(up, k) != 6 || !strchr("NSEWCR", up[k + 6]) || (k + 7 < up.size() && isAlnum(up[k + 7]))) continue;
                put("aud.reg", up.substr(k, 7), l);
                put("aud.cat", "Auditor's firm", l);
                for (size_t j = i; j + 6 > i && j < lines.size(); j--) {
                    bool found = false;
                    for (const Tok& t : lines[j].toks) {
                        string name = squeeze(t.text), nl = lower(name);
                        if (starts(nl, "for m/s")) name = trim(name.substr(7)); else if (starts(nl, "for ")) name = trim(name.substr(4)); else if (starts(nl, "m/s")) name = trim(name.substr(3)); else if (!any(nl, { "& co", "associates", "& company", " and co" })) continue;
                        while (!name.empty() && strchr(".,", name[0])) name = trim(name.substr(1));
                        while (!name.empty() && name.back() == ',') name.pop_back();
                        if (name.size() < 4 || name.size() > 70 || any(nl, { "behalf", "limited", "ltd" })) continue;
                        put("aud.name", name, lines[j]);
                        found = true;
                        break;
                    }
                    if (found || j == 0) break;
                }
                break;
            }
        }
        for (const char* w : { "membership no", "m. no", "m.no", "mem. no", "mem no", "membership number", "m no." }) {
            size_t p = low.find(w);
            if (p == string::npos || (p > 0 && isAlpha(low[p - 1]))) continue;
            string no = numberAfter(s, p + strlen(w), 5, 6);
            if (no.empty()) continue;
            if (!known("aud.mem_no")) {
                put("aud.mem_no", no, l);
                for (size_t j = i; j-- > 0 && j + 5 > i;) {
                    bool found = false;
                    for (const Tok& t : lines[j].toks) { string name = t.text; if (starts(lower(name), "ca ") || starts(lower(name), "ca. ")) name = trim(name.substr(3)); if (isName(name) && std::fabs(t.left - l.toks[0].left) < (t.left == t.right ? 1.5 : 90)) { put("aud.mem_name", name, lines[j]); found = true; break; } }
                    if (found) break;
                }
            }
            break;
        }
        // Dates at the foot of the statements
        for (const char* w : { "date", "dated" }) if (starts(low, w) || has(low, string(" ") + w + ":") || has(low, string(" ") + w + " :")) {
            size_t p = low.find(w);
            for (const Date& d : dates::find(s.substr(p))) {
                if (set.to && (d <= *set.to || dates::days(d) - dates::days(*set.to) > 900)) break;
                if (!set.to) break;
                if (boardReport) put("br.date", dates::show(d), l);
                else { put("bd.date", dates::show(d), l, "The date on the accounts. Check it with the minutes."); put("au.date", dates::show(d), l, "The date on the accounts. Check it with the auditor's report."); }
                break;
            }
            break;
        }
        for (const char* w : { "earnings", "authorised", "authorized" }) if (starts(low, w)) break;
    }
    if (!names.empty()) {
        auto most = std::max_element(names.begin(), names.end(), [](auto& a, auto& b) { return a.second < b.second; });
        string name = names[upper(firstName)] == most->second ? firstName : most->first;
        if (nameLine) put("co.name", name, *nameLine);
    }
    if (set.to && !lines.empty()) {
        Line whole;
        set.facts.push_back({ "fy.to", dates::show(*set.to), "", "", scanned, true });
        set.facts.push_back({ "fy.from", dates::show(dates::addDays(dates::addMonths(dates::addDays(*set.to, 1), -12), 0)), "", "A full year before the end. Change it if the company is younger.", scanned, true });
    }
    // Everyone who signed the accounts did so on that date.
    string date;
    for (const Fact& f : set.facts) if (f.key == "bd.date") date = f.value;
    if (!date.empty()) for (int i = 1; i <= people; i++) set.facts.push_back({ "sign." + std::to_string(i) + ".date", date, "", "The date on the accounts", scanned, true });
}

} // namespace aoc
