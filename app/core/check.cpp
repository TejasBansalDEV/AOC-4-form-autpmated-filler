#include "check.h"

#include <algorithm>
#include <cstdlib>

namespace aoc::check {

/// A pattern of A for a letter, 9 for a digit, and anything else as itself.
static bool shape(const string& s, const char* p) {
    size_t i = 0;
    for (; *p; p++, i++) {
        if (i >= s.size()) return false;
        if (*p == 'A' ? !(s[i] >= 'A' && s[i] <= 'Z') : *p == '9' ? !isDigit(s[i]) : s[i] != *p) return false;
    }
    return i == s.size();
}

bool validCin(const string& s) { return shape(s, "L99999AA9999AAA999999") || shape(s, "U99999AA9999AAA999999"); }
bool validPan(const string& s) { return shape(s, "AAAAA9999A"); }
bool validDin(const string& s) { return shape(s, "99999999"); }

namespace {

struct Run {
    const Filing& f;
    vector<Issue> list;
    const Form& form = Form::get();
    void error(const string& key, const string& text) { list.push_back({ true, key, text }); }
    void warn(const string& key, const string& text) { list.push_back({ false, key, text }); }
    string label(const string& key) { return form.labelOf(key); }

    void values() {
        bool lastYear = false;
        for (auto& r : form.rows) if (r->isYear() && !r->isTotal() && !f.get(r->key + ".py").empty()) lastYear = true;
        for (auto& s : form.sections)
            for (bool previous : { false, true }) {
                if (previous && !lastYear) continue;
                vector<string> empty;
                for (const Row* r : s->rows) for (const Col& c : r->cols) if (r->zeroIfNone(c) && (c.suffix == "py") == previous && f.get(r->cellKey(c)).empty()) empty.push_back(r->cellKey(c));
                if (!empty.empty())
                    error(empty[0], (empty.size() == 1 ? "1 amount box is" : std::to_string(empty.size()) + " amount boxes are") + " empty" + (previous ? " for the previous year" : "") + ". MCA needs a figure in each, with 0 where nothing applies.");
            }
        for (auto& r : form.rows) {
            if (r->isTotal()) continue;
            for (const Col& c : r->cols) {
                string key = r->cellKey(c), v = f.get(key);
                if (v.empty()) {
                    bool must = r->required || (!r->ifKey.empty() && !r->automatic && !r->may);
                    if (must && f.applies(*r) && c.suffix != "py" && c.suffix != "why") error(key, label(key) + " is missing.");
                    continue;
                }
                if (c.type == "date" && !dates::parse(v)) error(key, label(key) + ": use a date like 31/03/2026.");
                if (c.number()) {
                    auto n = num::parse(v);
                    if (!n) error(key, label(key) + ": this is not a number.");
                    else if (*n < 0 && !r->negative) error(key, label(key) + " cannot be negative.");
                    else if (c.type == "num" && *n % One != 0) error(key, label(key) + " must be a whole number.");
                    else if (c.type == "pct" && *n > 100 * One && starts(r->key, "p.")) error(key, label(key) + " cannot be more than 100.");
                }
            }
        }
    }

    void company() {
        string cin = f.get("co.cin"), mail = f.get("co.email");
        if (!cin.empty() && !validCin(cin)) error("co.cin", "The CIN is not in the right format, for example U12345DL2010PTC123456.");
        size_t at = mail.find('@');
        if (!mail.empty() && (at == string::npos || at == 0 || mail.find('@', at + 1) != string::npos || mail.find('.', at) == string::npos || mail.back() == '.' || mail.find(' ') != string::npos)) error("co.email", "The e-mail ID does not look right.");
        for (const char* k : { "aud.pan", "sa.pan" }) if (!f.get(k).empty() && !validPan(f.get(k))) error(k, label(k) + ": a PAN looks like ABCDE1234F.");
        for (const string g : { "sign", "brsign" }) {
            bool any = false;
            for (int i = 1; form.row(g + "." + std::to_string(i)); i++) {
                string p = g + "." + std::to_string(i) + ".", id = f.get(p + "id");
                const char* parts[] = { "id", "name", "role", "date" };
                if (std::all_of(parts, parts + 4, [&](const char* x) { return f.get(p + x).empty(); })) continue;
                any = true;
                for (const char* x : parts) if (f.get(p + x).empty()) error(p + x, label(p + x) + " is missing.");
                if (!id.empty() && !validDin(id) && !validPan(id)) error(p + "id", label(p + "id") + ": a DIN has 8 digits and a PAN looks like ABCDE1234F.");
            }
            if (!any) error(g + ".1.id", g == "sign" ? "Nobody is listed as signing the financial statements." : "Nobody is listed as signing the Board's report.");
        }
        string industry = f.get("gen.industry");
        bool exempt = starts(industry, "Banking") || starts(industry, "Insurance") || starts(industry, "Non-banking");
        if (!exempt && (starts(cin, "L") || f.zero("eq.close.paid") + f.zero("pr.close.paid") >= 50000000 * One || f.zero("pl.revenue.cy") >= 1000000000 * One))
            warn("co.cin", "This company may need AOC-4 XBRL and not AOC-4. It is listed, or has paid-up capital of Rs 5 crore or more, or turnover of Rs 100 crore or more.");
    }

    void order() {
        auto d = [&](const string& k) { return f.date(k); };
        auto from = d("fy.from"), to = d("fy.to"), board = d("bd.date"), audit = d("au.date"), agm = d("agm.date"), report = d("br.date"), due = d("agm.due");
        Date now = dates::today();
        if (from && *from < Date{ 2014, 4, 1 }) error("fy.from", "This form is for years that start on or after 01/04/2014.");
        if (from && to) {
            if (*to <= *from) error("fy.to", "The financial year must end after it starts.");
            else if (*to > dates::addMonths(*from, 18)) error("fy.to", "The financial year is longer than 18 months.");
        }
        if (from && d("fy.pto") && *d("fy.pto") >= *from) error("fy.pto", "The previous financial year must end before this one starts.");
        for (const char* k : { "bd.date", "bd.adj_date", "bd.order_date", "br.date", "au.date", "agm.date", "sa.date", "dec.res_date" })
            if (d(k) && *d(k) > now) error(k, label(k) + " cannot be in the future.");
        if (to && board && *board < *to) error("bd.date", "The Board approved the statements before the year ended.");
        if (board && report && *report < *board) error("br.date", "The Board's report cannot be approved before the financial statements.");
        for (int i = 1; form.row("sign." + std::to_string(i)); i++) {
            string k = "sign." + std::to_string(i) + ".date";
            auto signedOn = d(k);
            if (!signedOn) continue;
            if (*signedOn > now) error(k, label(k) + " cannot be in the future.");
            if (audit && *audit < *signedOn) error("au.date", "The auditors cannot sign before the directors sign the financial statements.");
            if (board && *signedOn != *board) warn(k, label(k) + " is not the date of the Board meeting. MCA's kit does not expect a later date, so check this on the website.");
        }
        for (int i = 1; form.row("brsign." + std::to_string(i)); i++) {
            string k = "brsign." + std::to_string(i) + ".date";
            auto signedOn = d(k);
            if (!signedOn) continue;
            if (*signedOn > now) error(k, label(k) + " cannot be in the future.");
            if (report && *signedOn < *report) error(k, "The Board's report cannot be signed before the meeting that approved it.");
        }

        string nature = f.get("bd.nature"), held = f.get("agm.held");
        bool opc = has(f.get("co.cin"), "OPC");
        if (starts(nature, "Revised")) {
            for (const char* k : { "bd.revision", "bd.inc28", "bd.aoc4", "bd.order_date" }) if (f.get(k).empty()) error(k, label(k) + " is needed for revised statements.");
            if (has(nature, "130") && !f.get("bd.revision").empty() && f.get("bd.revision") != "Both") error("bd.revision", "A revision under section 130 must be \"Both\".");
        } else if (f.get("bd.prov_filed") == "Yes" && f.get("bd.aoc4").empty()) error("bd.aoc4", "Enter the SRN of the provisional AOC-4 filed earlier.");
        if (starts(nature, "Adopted") && !opc && !held.empty() && held != "Yes") error("agm.held", "Adopted statements need an AGM that was held.");
        if (held == "Yes" || held == "No") {
            if (f.get("agm.due").empty()) error("agm.due", "Due date of AGM is missing.");
            if (f.get("agm.ext").empty()) error("agm.ext", "Whether any extension for AGM granted is missing.");
        }
        if (to && due && (*due < *to || *due > dates::addMonths(*to, 9))) error("agm.due", "The due date of the AGM must be within 9 months after the year ends.");
        if (agm) {
            if (to && *agm < *to) error("agm.date", "The AGM is before the year ended.");
            else if (board && *agm < *board) warn("agm.date", "The AGM is before the Board meeting that approved the statements.");
            else if (audit && *agm < *audit) warn("agm.date", "The AGM is before the auditors signed.");
        }
        string pro = f.get("dec.pro");
        if (!opc && pro.empty()) warn("dec.pro", "A practising professional must certify the form unless this is a One Person Company or a small company.");
        else if (starts(pro, "Company") && f.get("dec.pro_cop").empty()) error("dec.pro_cop", "A company secretary needs a certificate of practice number.");
        else if (!pro.empty() && !starts(pro, "Company") && f.get("dec.pro_mem").empty()) error("dec.pro_mem", "The professional's membership number is missing.");
    }

    void same(const string& a, const string& b, const string& text) {
        auto x = f.amount(a), y = f.amount(b);
        if (x && y && *x != *y) warn(a, text);
    }

    void figures() {
        for (const string y : { ".cy", ".py" }) {
            string when = y == ".cy" ? "current year" : "previous year";
            Dec gap = f.zero("bs.total_el" + y) - f.zero("bs.total_a" + y);
            if (gap != 0) error("bs.total_a" + y, "The balance sheet does not balance for the " + when + ". The difference is " + num::show(std::llabs(gap)) + ".");
            auto within = [&](const string& part, const string& whole, const string& text) { if (f.zero(part + y) > f.zero(whole + y)) error(part + y, text + " (" + when + ")."); };
            within("ba.total", "bs.lt_borrow", "Unsecured long-term borrowings are more than all long-term borrowings");
            within("bb.total", "bs.st_borrow", "Unsecured short-term borrowings are more than all short-term borrowings");
            within("ba.guar", "ba.total", "Long-term borrowings guaranteed by directors are more than the total");
            within("bb.guar", "bb.total", "Short-term borrowings guaranteed by directors are more than the total");
            within("bc.dir", "bc.total", "Loans due by directors are more than the total loans and advances");
            within("bd2.dir", "bd2.total", "Doubtful loans due by directors are more than the total");
            within("be.dir", "be.total", "Debt due by directors is more than total trade receivables");
            if (f.zero("bc.net" + y) + f.zero("bd2.net" + y) > f.zero("bs.lt_loans" + y)) error("bc.net" + y, "The loans and advances break-up is more than the balance sheet figure (" + when + ").");
            if (f.zero("be.net" + y) != f.zero("bs.receivables" + y)) error("be.net" + y, "Net trade receivables in the break-up differ from the balance sheet (" + when + ").");
        }

        Dec profit = f.zero("pl.profit.cy"), moved = f.zero("bs.reserves.cy") - f.zero("bs.reserves.py");
        if (f.amount("pl.profit.cy") && profit != moved)
            warn("bs.reserves.cy", "Reserves moved by " + num::show(moved) + " but the profit is " + num::show(profit) + ". Check that dividends, premium or adjustments explain this.");

        const char* ends[][3] = { { "open", "py", "start" }, { "close", "cy", "end" } };
        for (auto& e : ends) {
            string k = e[0];
            Dec table = f.zero("eq." + k + ".paid") + f.zero("pr." + k + ".paid"), sheet = f.zero(string("bs.share_capital.") + e[1]);
            if (table != sheet) error("eq." + k + ".paid", string("Paid-up capital at the ") + e[2] + " of the year is " + num::show(table) + " in the share table but " + num::show(sheet) + " in the balance sheet.");
        }

        same("p.depr", "pl.depr.cy", "Depreciation in the balance sheet details differs from profit and loss.");
        same("q.eps_b", "pl.eps_b2.cy", "Basic earnings per share differs from profit and loss.");
        same("q.eps_d", "pl.eps_d2.cy", "Diluted earnings per share differs from profit and loss.");
        if (f.get("rp.any") == "No" && f.zero("p.as18") + f.zero("q.rpt") > 0) error("rp.any", "Related party amounts are entered, but the answer here is No.");
        string industry = f.get("gen.industry");
        if (f.get("gen.sch3") == "No" && (starts(industry, "Commercial") || starts(industry, "Non-banking"))) error("gen.sch3", "Schedule III must be Yes for this type of industry.");
        Dec products = 0;
        for (int i = 1; form.row("prod." + std::to_string(i)); i++) products += f.zero("prod." + std::to_string(i) + ".turn");
        if (f.zero("pl.revenue.cy") > 0 && f.get("prod.count") == "0") error("prod.count", "There is revenue, so at least one product or service category is needed.");
        if (products > f.zero("pl.revenue.cy")) error("prod.1.turn", "Turnover of the product categories is more than revenue from operations.");
        for (auto& r : form.rows)
            if ((starts(r->key, "eq.") || starts(r->key, "pr.")) && r->type == "grid" && !r->isTotal() && !aoc::ends(r->key, ".open") && f.zero(r->key + ".premium") != 0 && f.zero(r->key + ".shares") == 0)
                error(r->key + ".premium", r->fullLabel() + ": premium needs a number of shares.");
        if (f.get("sub.is") == "Yes" && !f.get("sub.hold_cin").empty() && f.get("sub.hold_cin") == f.get("co.cin")) error("sub.hold_cin", "The holding company's CIN is the same as this company's.");

        vector<Dec> big;
        for (auto& r : form.rows) if (r->isYear() && !r->isTotal() && r->type == "amt") if (Dec v = std::llabs(f.zero(r->key + ".cy"))) big.push_back(v);
        if (big.size() >= 5 && std::all_of(big.begin(), big.end(), [](Dec v) { return v % (100 * One) == 0; }))
            warn("bs.share_capital.cy", "Every figure ends in 00. The form needs exact rupees, not rounded hundreds, thousands or lakhs.");
        else if (big.size() >= 5 && f.zero("bs.total_a.cy") < 100000 * One)
            warn("bs.total_a.cy", "Total assets are under Rs 1 lakh. Check that the figures are in rupees and not in thousands or lakhs.");
    }
};

} // namespace

vector<Issue> run(const Filing& f) {
    Run r{ f, {} };
    r.values();
    r.company();
    r.order();
    r.figures();
    for (const string& k : f.unconfirmed) if (Form::get().find(k)) r.error(k, r.label(k) + ": read from a scan. Compare it with the document and mark it correct.");
    for (auto& s : f.stated) {
        auto theirs = num::parse(s.second);
        Dec ours = f.zero(s.first);
        if (theirs && std::llabs(*theirs - ours) > One && Form::get().find(s.first))
            r.error(s.first, r.label(s.first) + ": the document shows " + num::show(*theirs) + " but the lines here add up to " + num::show(ours) + ".");
    }
    std::stable_sort(r.list.begin(), r.list.end(), [](const Issue& a, const Issue& b) { return a.error > b.error; });
    return r.list;
}

bool anyError(const vector<Issue>& issues) { return std::any_of(issues.begin(), issues.end(), [](const Issue& i) { return i.error; }); }

optional<Date> dueDate(const Filing& f, string& why) {
    string nature = f.get("bd.nature");
    auto plus = [](optional<Date> d, int n) { return d ? optional<Date>(dates::addDays(*d, n)) : optional<Date>(); };
    if (starts(nature, "Revised")) { why = "30 days from the order"; return plus(f.date("bd.order_date"), 30); }
    if (has(f.get("co.cin"), "OPC")) { why = "180 days from the end of the year, for a One Person Company"; return plus(f.date("fy.to"), 180); }
    auto due = f.date("agm.ext_due") ? f.date("agm.ext_due") : f.date("agm.due"), held = f.date("bd.adj_date") ? f.date("bd.adj_date") : f.date("agm.date");
    why = "30 days from the AGM or its due date";
    if (starts(nature, "Provisional")) return plus(f.date("agm.date") ? f.date("agm.date") : due, 30);
    return plus(held && due ? (*held < *due ? held : due) : held ? held : due, 30);
}

vector<string> alsoNeeded(const Filing& f) {
    vector<string> r = { "Extract of Board's Report (linked form)", "Extract of Auditor's Report, standalone (linked form)" };
    if (f.get("sub.has") == "Yes") r.push_back("AOC-1 (linked form)");
    if (f.get("rp.any") == "Yes") r.push_back("AOC-2 (linked form)");
    if (f.get("gen.cfs") == "Yes") { r.push_back("AOC-4 CFS (linked form)"); r.push_back("Extract of Auditor's Report, consolidated (linked form)"); }
    string csr = f.get("csr.app");
    if ((starts(csr, "Section") || starts(csr, "Report")) && !starts(f.get("bd.nature"), "Provisional")) r.push_back("CSR-2 (linked form)");
    r.push_back("Signed copy of the financial statements with the auditors' report (attachment)");
    if (f.get("cag.supp") == "Yes") r.push_back("Supplementary or test audit report (attachment)");
    if (f.get("cag.comment") == "Yes") r.push_back("Comments of CAG of India (attachment)");
    if (f.get("sa.app") == "Yes") r.push_back("Secretarial audit report (attachment)");
    if (f.get("bd.adjourned") == "Yes") r.push_back("Statement of why the statements were not adopted in the AGM (attachment)");
    if (f.get("agm.held") == "No") r.push_back("Statement of why the AGM was not held (attachment)");
    return r;
}

} // namespace aoc::check
