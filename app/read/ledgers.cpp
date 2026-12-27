// Trial balances, accounts with two sides and Tally files: everything that lists ledgers instead of heads.
#include "extract.h"
#include "../core/json.h"
#include "../core/xml.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>

namespace aoc {

static const std::map<string, string>& byGroup() {
    static const std::map<string, string> m = {
        { "capital account", "bs.share_capital" }, { "reserves & surplus", "bs.reserves" }, { "profit & loss a/c", "bs.reserves" },
        { "secured loans", "bs.lt_borrow" }, { "unsecured loans", "bs.lt_borrow" }, { "loans (liability)", "bs.lt_borrow" }, { "bank od a/c", "bs.st_borrow" }, { "bank occ a/c", "bs.st_borrow" },
        { "sundry creditors", "bs.tp_other" }, { "duties & taxes", "bs.other_cl" }, { "provisions", "bs.st_prov" }, { "current liabilities", "bs.other_cl" },
        { "fixed assets", "bs.ppe" }, { "investments", "bs.nc_inv" }, { "stock-in-hand", "bs.inventory" }, { "sundry debtors", "bs.receivables" }, { "cash-in-hand", "bs.cash" }, { "bank accounts", "bs.cash" },
        { "loans & advances (asset)", "bs.st_loans" }, { "deposits (asset)", "bs.other_ca" }, { "current assets", "bs.other_ca" }, { "misc. expenses (asset)", "bs.other_nca" },
        { "purchase accounts", "pl.purchases" }, { "direct expenses", "pl.other_exp" }, { "indirect expenses", "pl.other_exp" }, { "direct incomes", "pl.d_service" }, { "indirect incomes", "pl.oi_oth" },
        { "sales accounts", "" }, { "suspense a/c", "" }, { "branch / divisions", "" }, { "primary", "" }
    };
    return m;
}

/// Tally lets people write "Expenses (Indirect)" and "Cash-in-hand" in several ways.
static string groupName(const string& group) {
    string s = lower(squeeze(group));
    s = replaceAll(s, " and ", " & ");
    static const std::map<string, string> other = {
        { "expenses (indirect)", "indirect expenses" }, { "expenses (direct)", "direct expenses" }, { "income (indirect)", "indirect incomes" }, { "income (direct)", "direct incomes" }, { "indirect income", "indirect incomes" }, { "direct income", "direct incomes" },
        { "bank accounts (banks)", "bank accounts" }, { "bank od account", "bank od a/c" }, { "bank occ account", "bank occ a/c" }, { "retained earnings", "reserves & surplus" }, { "stock in hand", "stock-in-hand" }, { "cash in hand", "cash-in-hand" },
        { "misc expenses (asset)", "misc. expenses (asset)" }, { "profit & loss account", "profit & loss a/c" }, { "suspense account", "suspense a/c" }, { "branch/divisions", "branch / divisions" }, { "loans (liabilities)", "loans (liability)" }, { "sales account", "sales accounts" }, { "purchase account", "purchase accounts" }
    };
    auto h = other.find(s);
    return h == other.end() ? s : h->second;
}

bool knownGroup(const string& group) { return byGroup().count(groupName(group)) > 0; }

/// Whether one of Tally's own groups can stand inside the other
static bool canHold(const string& outer, const string& inner) {
    static const std::map<string, string> parents = {
        { "reserves & surplus", "capital account" }, { "bank od a/c", "loans (liability)" }, { "bank occ a/c", "loans (liability)" }, { "secured loans", "loans (liability)" }, { "unsecured loans", "loans (liability)" },
        { "duties & taxes", "current liabilities" }, { "provisions", "current liabilities" }, { "sundry creditors", "current liabilities" },
        { "stock-in-hand", "current assets" }, { "deposits (asset)", "current assets" }, { "loans & advances (asset)", "current assets" }, { "sundry debtors", "current assets" }, { "cash-in-hand", "current assets" }, { "bank accounts", "current assets" }
    };
    if (!knownGroup(outer) || !knownGroup(inner)) return true;
    auto p = parents.find(groupName(inner));
    return p != parents.end() && p->second == groupName(outer);
}

static bool any(string_view s, std::initializer_list<const char*> words) { for (const char* w : words) if (has(s, w)) return true; return false; }

static string byName(const string& s) {
    if (any(s, { "share capital" })) return "bs.share_capital";
    if (any(s, { "securities premium", "general reserve", "retained earning", "profit & loss a", "profit and loss a", "surplus" })) return "bs.reserves";
    if (any(s, { "accumulated depreciation", "provision for depreciation" })) return "bs.ppe";
    if (any(s, { "depreciation", "amortisation", "amortization" })) return "pl.depr";
    if (any(s, { "director", "managerial" }) && any(s, { "remuneration", "salary", "sitting" }) && !any(s, { "payable" })) return "pl.mgr_rem";
    if (any(s, { "audit" }) && any(s, { "fee", "remuneration" }) && !any(s, { "payable", "internal", "secretarial" })) return "pl.audit_fee";
    if (any(s, { "payable", "outstanding" })) return "";
    if (any(s, { "salar", "wages", "bonus", "staff", "employee", "provident fund contribution", "esi contribution", "esic contribution", "employer", "gratuity" }) && !any(s, { "advance", "loan" })) return "pl.employee";
    if (any(s, { "insurance" }) && !any(s, { "prepaid" })) return "pl.insurance";
    if (any(s, { "electric", "power", "fuel", "diesel" })) return "pl.power";
    if (any(s, { "interest received", "interest income", "interest on fd", "interest on fixed", "interest on deposit", "interest on it refund", "interest on income tax refund", "interest from" })) return "pl.oi_int";
    if (any(s, { "interest", "bank charges", "loan processing", "finance cost", "finance charge" }) && !any(s, { "accrued", "receivable" })) return "pl.finance";
    if (any(s, { "dividend received", "dividend income" })) return "pl.oi_div";
    if (any(s, { "deferred tax" })) return "pl.def_tax";
    if (any(s, { "income tax", "current tax", "provision for tax" })) return "pl.cur_tax";
    return "";
}

/// Everyday names of ledgers that stand in no known group. The side tells an asset from a debt and a cost from an income.
static string everyday(const string& s, Dec side, string* hint) {
    bool dr = side < 0, cr = side > 0;
    auto say = [&](const char* text) { if (hint) *hint = text; };
    if (any(s, { "receivable", "recoverable", "refund due", "advance tax", "input gst", "input cgst", "input sgst", "input igst", "input tax", "gst credit", "tcs" }) && dr) return any(s, { "trade receivable" }) ? "bs.receivables" : "bs.st_loans";
    if (any(s, { "debtor" })) return cr ? "bs.other_cl" : "bs.receivables";
    if (any(s, { "creditor" })) return dr ? "bs.st_loans" : any(s, { "expense" }) ? "bs.other_cl" : any(s, { "msme", "micro" }) ? "bs.tp_msme" : "bs.tp_other";
    if (any(s, { "share application" })) return "bs.share_app";
    if (any(s, { "provision for" }) && !dr) return "bs.st_prov";
    if (any(s, { "payable", "outstanding", "output gst", "output cgst", "output sgst", "output igst", "tds", "gst", "duties", "advance from", "advances from" })) return dr ? "bs.st_loans" : "bs.other_cl";
    if (any(s, { "prepaid", "accrued interest", "interest accrued" }) && dr) return "bs.other_ca";
    if (any(s, { "export" }) && any(s, { "sale" })) return "?e";
    if (any(s, { "sales return", "return inward" })) return "?d";
    if (any(s, { "purchase return", "return outward" })) return "pl.purchases";
    if ((starts(s, "sale") || ends(s, " sales") || ends(s, " sale") || has(s, "revenue from")) && !dr && !any(s, { "sale of asset", "sale of car", "sale of vehicle", "sale of fixed" })) return any(s, { "service" }) ? "pl.d_service" : "?d";
    if (any(s, { "raw material" })) return "pl.materials";
    if (starts(s, "purchase") || ends(s, " purchase") || ends(s, " purchases")) return "pl.purchases";
    if (any(s, { "fixed deposit", "fdr", "term deposit" }) && dr) { say("Deposits for more than a year belong to other non-current assets"); return "bs.cash"; }
    if (any(s, { "security deposit", "deposit with", "electricity deposit", "rent deposit" }) && dr) return "bs.other_nca";
    if (any(s, { "loan", "borrowing", "debenture" }) && !any(s, { "charges", "processing" })) { if (dr) return "bs.st_loans"; say("Move it to short term borrowings if it is due within a year"); return "bs.lt_borrow"; }
    if (any(s, { "investment", "mutual fund", "shares in", "shares of" }) && dr) return "bs.nc_inv";
    if (any(s, { "software", "goodwill", "trademark", "trade mark", "patent" }) && dr && !any(s, { "expense", "charges", "subscription" })) return "bs.intangible";
    if (any(s, { "work in progress", "work-in-progress" }) && dr) return "bs.cwip";
    if (any(s, { "furniture", "computer", "laptop", "printer", "plant", "machinery", "vehicle", "motor car", "building", "land", "equipment", "air condition", "mobile phone", "fixture", "fixed asset", "tools", "scooter", "generator" }) && dr && !any(s, { "repair", "maintenance", "expense", "hire", "rent", "running" })) return "bs.ppe";
    if ((s == "cash" || starts(s, "cash ") || ends(s, " cash") || has(s, "cash-in-hand")) && dr) return "bs.cash";
    if (has(s, " bank") || starts(s, "bank") || ends(s, "bank a/c")) if (!any(s, { "charge", "interest", "commission" })) { if (cr) { say("Overdrawn, so it counts as a short-term borrowing"); return "bs.st_borrow"; } return "bs.cash"; }
    if (any(s, { "advance" })) return dr ? "bs.st_loans" : "bs.other_cl";
    if (any(s, { "commission received", "discount received", "rent received", "income", "profit on sale", "written back", "misc. receipt", "miscellaneous receipt" }) && !dr) return "pl.oi_oth";
    if (any(s, { "commission", "consultancy", "service", "professional", "job work", "fees" }) && cr && any(s, { "received", "charges", "fees", "consultancy", "service" })) return "pl.d_service";
    if (dr && any(s, { "expense", "exp.", "charges", "fees", "rent", "travel", "conveyance", "printing", "stationery", "telephone", "internet", "postage", "courier", "legal", "professional", "repair", "maintenance", "commission", "discount", "freight", "cartage", "carriage", "advertis", "promotion", "donation", "subscription", "round", "office", "website", "hire", "bad debt", "written off", "loss on", "rates and taxes", "consultancy", "job work", "packing", "clearing", "labour", "security", "water", "festival", "misc", "tour", "hotel", "business", "roc", "filing", "membership", "loading", "refreshment" })) return "pl.other_exp";
    return "";
}

string guessHead(const string& name, const string& group, optional<Dec> credit, string* hint) {
    // The total of one of Tally's groups goes by its own name, not by the group around it.
    string low = replaceAll(lower(name), "\xE2\x80\x99", "'"), g = groupName(knownGroup(name) ? name : group), hit = byName(low);
    auto say = [&](const char* text) { if (hint) *hint = text; };
    if (any(low, { "opening stock", "closing stock" }) && (g.empty() || !byGroup().count(g) || g == "stock-in-hand")) {
        // On the assets side the closing stock is what is left. In the profit and loss account it goes against the opening stock.
        return has(low, "closing") && !has(low, "opening") && credit.value_or(0) < 0 ? "bs.inventory" : "pl.chg_sit";
    }
    if (g == "sales accounts") {
        bool out = has(low, "export");
        if (any(low, { "service", "consult", "commission", "fees", "job work", "labour", "software" })) return out ? "pl.e_service" : "pl.d_service";
        if (has(low, "manufactur")) return out ? "pl.e_made" : "pl.d_made";
        return out ? "?e" : "?d";
    }
    auto known = byGroup().find(g);
    if (known == byGroup().end()) {
        // A name such as "Sundry Debtors" can itself be the group
        auto self = byGroup().find(groupName(name));
        if (self != byGroup().end()) return groupName(name) == "sales accounts" ? "?d" : self->second;
        double score = 0;
        string head = matchRow(normal(name), "", "", &score);
        if (credit.value_or(0) > 0 && (head == "pl.cur_tax" || hit == "pl.cur_tax")) return "bs.st_prov";
        if (score >= 0.95 && !head.empty() && !Form::get().row(head)->isTotal() && Form::get().row(head)->isYear()) return head;
        if (hit.empty() || ((hit == "pl.finance" || hit == "pl.employee" || hit == "pl.power") && credit.value_or(0) > 0)) { string day = everyday(low, credit.value_or(0), hint); if (!day.empty()) return day; }
        return hit;
    }
    string head = known->second;
    bool expense = ends(g, "expenses"), income = ends(g, "incomes");
    if (expense) {
        if (starts(hit, "pl.") && !starts(hit, "pl.oi_")) return hit;
        if (any(low, { "discount received" })) return "pl.oi_oth";
        return head;
    }
    if (income) {
        if (starts(hit, "pl.oi_")) return hit;
        if (has(low, "interest")) return "pl.oi_int";
        if (has(low, "dividend")) return "pl.oi_div";
        if (g == "direct incomes" || head == "pl.oi_oth") return head;
    }
    if (g == "capital account") {
        if (hit == "bs.reserves" || any(low, { "reserve", "premium", "surplus" })) return "bs.reserves";
        if (has(low, "share application")) return "bs.share_app";
        return head;
    }
    if (g == "sundry debtors" && credit.value_or(0) > 0) { say("They have a credit balance, so they count as advances from customers"); return "bs.other_cl"; }
    if (g == "sundry creditors" && credit.value_or(0) < 0) { say("They have a debit balance, so they count as advances to suppliers"); return "bs.st_loans"; }
    if (g == "bank accounts" && credit.value_or(0) > 0) { say("Overdrawn, so it counts as a short-term borrowing"); return "bs.st_borrow"; }
    if (g == "duties & taxes" && credit.value_or(0) < 0) { say("Taxes to get back or to set off"); return "bs.st_loans"; }
    if (g == "sundry creditors" && any(low, { "msme", "micro", "small enterprise" })) return "bs.tp_msme";
    if (g == "fixed assets") {
        if (any(low, { "software", "goodwill", "trade mark", "trademark", "patent", "licence", "license", "website", "copyright" })) return "bs.intangible";
        if (any(low, { "work in progress", "work-in-progress", "wip" })) return "bs.cwip";
    }
    if (g == "provisions" || g == "current liabilities") {
        if (has(low, "deferred tax")) return credit.value_or(0) < 0 ? "bs.dta" : "bs.dtl";
        if (any(low, { "provision" })) return "bs.st_prov";
    }
    if (g == "current assets" || g == "loans & advances (asset)") {
        if (has(low, "deferred tax")) return "bs.dta";
        if (any(low, { "fixed deposit", "fdr" }) && g == "current assets") return "bs.cash";
    }
    if (g == "secured loans" || g == "unsecured loans" || g == "loans (liability)") say("Move it to short term borrowings if it is due within a year");
    if (g == "misc. expenses (asset)") say("Check it: such costs are now mostly charged to profit and loss");
    return head;
}

vector<Ledger> onlyLedgers(const vector<Ledger>& rows, bool flat) {
    size_t n = rows.size();
    vector<size_t> end(n);   // the row after everything that belongs to row i
    vector<bool> parent(n, false);
    bool styled = false;     // whether indents tell anything
    bool tally = false;      // names of Tally groups stand in the list
    for (const Ledger& r : rows) { styled |= std::fabs(r.indent - rows[0].indent) > 0.01; tally |= knownGroup(r.name); }
    for (size_t i = n; i-- > 0;) {
        end[i] = i + 1;
        if (flat) continue;
        Dec a = rows[i].cy.value_or(0), b = rows[i].py.value_or(0);
        if (a == 0 && b == 0) { // a heading without a figure
            if (knownGroup(rows[i].name) && i + 1 < n && styled && rows[i + 1].indent > rows[i].indent + 0.01) { size_t j = i + 1; while (j < n && rows[j].indent > rows[i].indent + 0.01) j++; end[i] = j; parent[i] = true; }
            continue;
        }
        Dec x = 0, y = 0;
        size_t j = i + 1, kids = 0;
        while (j < n && kids < 3000) {
            if (styled && rows[j].indent < rows[i].indent - 0.01) break;
            if (!canHold(rows[i].name, rows[j].name)) break;
            x += rows[j].cy.value_or(0);
            y += rows[j].py.value_or(0);
            kids++;
            size_t next = end[j];
            bool inside = styled && rows[i + 1].indent > rows[i].indent + 0.01;
            bool sure = inside || knownGroup(rows[i].name) || (kids >= 2 && !styled && tally) || (rows[i].bold && !rows[i + 1].bold);
            if (x == a && y == b && sure) { end[i] = next; parent[i] = true; break; }
            j = next;
        }
    }
    vector<Ledger> out;
    vector<std::pair<size_t, string>> open; // end and name of the groups around the current row
    for (size_t i = 0; i < n; i++) {
        while (!open.empty() && open.back().first <= i) open.pop_back();
        if (parent[i]) { open.emplace_back(end[i], rows[i].name); continue; }
        Ledger l = rows[i];
        if (l.cy.value_or(0) == 0 && l.py.value_or(0) == 0) continue;
        if (l.group.empty()) {
            for (size_t k = open.size(); k-- > 0;) if (knownGroup(open[k].second)) { l.group = open[k].second; break; }
            if (l.group.empty() && !open.empty()) l.group = open.back().second;
        }
        out.push_back(l);
    }
    return out;
}

void addLedgers(FoundSet& set, const vector<Ledger>& ledgers, const Store::Map& remembered) {
    set.ledgers = true;
    bool purchases = false, materials = false;
    for (const Ledger& l : ledgers) {
        string g = groupName(l.group);
        if (g == "purchase accounts" || groupName(l.name) == "purchase accounts") { purchases = true; if (has(lower(l.name), "raw material")) materials = true; }
    }
    // Hundreds of parties belong to a few heads, so each kind makes one line.
    static const std::set<string> together = { "sundry creditors", "sundry debtors", "bank accounts", "cash-in-hand", "duties & taxes" };
    struct Bucket { Dec cy = 0, py = 0; int count = 0; string group, name; };
    std::map<string, Bucket> buckets;
    auto add = [&](const string& name, const string& group, optional<Dec> cy, optional<Dec> py, const string& more) {
        Found f;
        f.label = name;
        f.where = f.group = group;
        f.credit = true;
        f.cy = cy;
        f.py = py;
        Dec side = cy.value_or(0) != 0 ? *cy : py.value_or(0);
        auto known = remembered.find(name);
        if (known != remembered.end() && (known->second.empty() || Form::get().row(known->second))) { f.target = known->second; f.hint = "As you chose before"; }
        else {
            f.target = guessHead(name, group, side, &f.hint);
            if (!f.target.empty() && f.target[0] == '?') {
                string kind = materials ? "made" : purchases ? "traded" : "service";
                f.hint = materials ? "Taken as goods made. Change it if they are traded or a service." : purchases ? "Taken as goods traded. Change it if they are made or a service." : "Taken as services, because there are no purchases";
                f.target = (f.target == "?e" ? "pl.e_" : "pl.d_") + kind;
            }
            if (f.target.empty() && f.hint.empty()) f.hint = "Choose where it goes";
        }
        if (!more.empty()) f.hint = more + (f.hint.empty() ? "" : ". " + f.hint);
        set.rows.push_back(f);
    };
    std::map<string, int> size;
    for (const Ledger& l : ledgers) size[groupName(l.group)]++;
    for (const Ledger& l : ledgers) {
        string n = lower(l.name), g = groupName(l.group);
        if (starts(n, "difference in opening")) { set.notes.push_back("Tally shows a difference in opening balances of " + num::show(std::llabs(l.cy.value_or(0))) + ". Correct it in Tally first."); continue; }
        if (!together.count(g) || size[g] < 2 || remembered.count(l.name)) { add(l.name, l.group, l.cy, l.py, ""); continue; }
        // A debtor with a credit balance is not a debtor. Each year is looked at on its own.
        string usual = guessHead(l.name, l.group, {});
        for (int last = 0; last < 2; last++) {
            const optional<Dec>& v = last ? l.py : l.cy;
            if (!v || *v == 0) continue;
            string head = guessHead(l.name, l.group, *v);
            Bucket& b = buckets[g + "|" + (head == usual ? "0" : "1") + head];
            b.group = l.group;
            b.name = head == usual ? l.group + (head == "bs.tp_msme" ? " (micro and small)" : "") : l.group + (*v > 0 ? " with a credit balance" : " with a debit balance");
            (last ? b.py : b.cy) += *v;
            if (!last || !l.cy || *l.cy == 0) b.count++;
        }
    }
    for (auto& b : buckets) {
        string head = b.first.substr(b.first.rfind('|') + 2);
        optional<Dec> py;
        for (const Ledger& l : ledgers) if (l.py) py = b.second.py;
        add(b.second.name, b.second.group, b.second.cy, py, std::to_string(b.second.count) + (b.second.count == 1 ? " ledger" : " ledgers put together"));
        Found& f = set.rows.back();
        if (!remembered.count(b.second.name)) f.target = head;
    }
    // A trial balance has the stock of the first day. That of the last day is counted, not booked.
    bool opening = false, closing = false;
    for (const Ledger& l : ledgers) {
        string n = lower(l.name), g = groupName(l.group);
        opening |= has(n, "opening stock") || purchases || starts(n, "purchase") || ends(n, " purchase") || ends(n, " purchases");
        closing |= has(n, "closing stock") || (g == "stock-in-hand" && !has(n, "opening stock")) || (groupName(n) == "stock-in-hand");
    }
    set.asksStock = opening && !closing;
    std::stable_sort(set.rows.begin(), set.rows.end(), [](const Found& a, const Found& b) {
        auto place = [](const Found& f) { if (f.target.empty()) return (size_t)0; auto& rows = Form::get().rows; for (size_t i = 0; i < rows.size(); i++) if (rows[i]->key == f.target) return i + 1; return (size_t)0; };
        return place(a) < place(b);
    });
}

// ---- Tally files

bool isTally(const string& text) {
    string head = text.substr(0, 200000);
    if (has(head, "<ENVELOPE") || has(head, "<TALLYMESSAGE") || has(head, "<TALLYREQUEST")) return true;
    return (head.find('{') < 5 || head.find('[') < 5) && (has(lower(head), "\"tallymessage\"") || has(lower(head), "\"dspdispname\"") || has(lower(head), "\"closingbalance\"") || has(lower(head), "\"envelope\""));
}

/// "-1,250.00", "1250.00 Dr" and "-$ 10.00 = -850.00" as a number with credit positive
static optional<Dec> tallyAmount(string s) {
    size_t eq = s.rfind('=');
    if (eq != string::npos) s = s.substr(eq + 1);
    s = trim(s);
    if (s.empty()) return {};
    string low = lower(s);
    bool dr = ends(low, "dr"), cr = ends(low, "cr");
    string t;
    for (char c : s) if (isDigit(c) || c == '.' || c == '-') t += c;
    auto v = num::parse(t);
    if (!v) return {};
    if (dr) return -std::llabs(*v);
    if (cr) return std::llabs(*v);
    return v;
}

/// Tally 7 saves the same data as JSON. This gives it the shape of the XML.
static void fromJson(const Json& j, Xml& to) {
    if (j.kind == Json::Object) {
        for (auto& f : j.fields) {
            string name = upper(f.first);
            if (name == "METADATA" && f.second.kind == Json::Object) {
                for (auto& m : f.second.fields) { string k = upper(m.first); if (k == "TYPE") to.name = upper(m.second.text); to.attrs.emplace_back(k, m.second.text); }
                continue;
            }
            const Json& v = f.second;
            auto add = [&](const Json& x) { auto e = std::make_unique<Xml>(); e->name = name; fromJson(x, *e); to.kids.push_back(std::move(e)); };
            if (v.kind == Json::List) for (auto& x : v.items) add(x); else add(v);
        }
    }
    else if (j.kind == Json::List) for (auto& x : j.items) { auto e = std::make_unique<Xml>(); e->name = "ITEM"; fromJson(x, *e); to.kids.push_back(std::move(e)); }
    else to.text = j.text;
}

static string inner(const Xml& n, const char* name) { const Xml* k = n.kid(name); return k ? trim(k->all()) : ""; }

vector<Ledger> tallyAnswer(const string& text) {
    auto doc = Xml::parse(text);
    if (auto e = doc->find("LINEERROR"); !e.empty()) throw Fail("TallyPrime said: " + trim(e[0]->all()));
    vector<Ledger> list;
    doc->each("LEDGER", [&](const Xml& l) {
        Ledger g;
        g.name = trim(l.attr("NAME"));
        if (g.name.empty()) g.name = inner(l, "NAME");
        if (g.name.empty()) return;
        string parent = inner(l, "PARENT"), primary = inner(l, "AOC4GROUP");
        g.group = knownGroup(parent) || primary.empty() ? parent : primary;
        g.cy = tallyAmount(inner(l, "CLOSINGBALANCE")).value_or(0);
        list.push_back(g);
    });
    return list;
}

string tallyRequest(const string& company, const Date& from, const Date& to) {
    auto day = [](const Date& d) { string s = dates::show(d); return s.substr(6, 4) + s.substr(3, 2) + s.substr(0, 2); };
    string co = company.empty() ? "" : "<SVCURRENTCOMPANY>" + escapeXml(company) + "</SVCURRENTCOMPANY>";
    return "<ENVELOPE><HEADER><VERSION>1</VERSION><TALLYREQUEST>Export</TALLYREQUEST><TYPE>Collection</TYPE><ID>Aoc4Ledgers</ID></HEADER><BODY><DESC><STATICVARIABLES><SVEXPORTFORMAT>$$SysName:XML</SVEXPORTFORMAT>" + co +
        "<SVFROMDATE TYPE=\"Date\">" + day(from) + "</SVFROMDATE><SVTODATE TYPE=\"Date\">" + day(to) + "</SVTODATE></STATICVARIABLES><TDL><TDLMESSAGE>"
        "<COLLECTION NAME=\"Aoc4Ledgers\" ISMODIFY=\"No\"><TYPE>Ledger</TYPE><NATIVEMETHOD>Name</NATIVEMETHOD><NATIVEMETHOD>Parent</NATIVEMETHOD><NATIVEMETHOD>ClosingBalance</NATIVEMETHOD><COMPUTE>Aoc4Group:$_PrimaryGroup</COMPUTE></COLLECTION>"
        "</TDLMESSAGE></TDL></DESC></BODY></ENVELOPE>";
}

FoundSet readTally(const string& text, const string& source) {
    std::unique_ptr<Xml> doc;
    size_t first = text.find_first_not_of(" \t\r\n");
    if (first != string::npos && (text[first] == '{' || text[first] == '[')) { doc = std::make_unique<Xml>(); doc->name = "ENVELOPE"; fromJson(Json::parse(text), *doc); }
    else {
        // A file can hold several envelopes one after the other
        string body = text;
        size_t q = body.find("?>");
        if (q != string::npos && q < 200) body = body.substr(q + 2);
        doc = Xml::parse("<ALL>" + body + "</ALL>");
    }
    if (auto e = doc->find("LINEERROR"); !e.empty()) throw Fail("Tally said: " + trim(e[0]->all()));
    FoundSet set;
    set.source = source;

    // Masters: every ledger with its parent group
    std::map<string, string> parents;
    doc->each("GROUP", [&](const Xml& g) { string n = trim(g.attr("NAME")); if (n.empty()) n = inner(g, "NAME"); if (!n.empty()) parents[lower(n)] = inner(g, "PARENT"); });
    auto groupOf = [&](string g) {
        string first = g;
        for (int i = 0; i < 20 && !g.empty() && !knownGroup(g); i++) { auto p = parents.find(lower(g)); if (p == parents.end()) return first; g = p->second; }
        return g.empty() || groupName(g) == "primary" ? first : g;
    };
    vector<Ledger> ledgers;
    bool closing = false, opening = false;
    doc->each("LEDGER", [&](const Xml& l) {
        Ledger g;
        g.name = trim(l.attr("NAME"));
        if (g.name.empty()) g.name = inner(l, "NAME");
        if (g.name.empty()) return;
        g.group = groupOf(inner(l, "PARENT"));
        g.cy = tallyAmount(inner(l, "CLOSINGBALANCE"));
        g.py = tallyAmount(inner(l, "OPENINGBALANCE"));
        // Opening balances of incomes and expenses are not last year's figures.
        string head = groupName(g.group);
        if (head == "sales accounts" || head == "purchase accounts" || ends(head, "expenses") || ends(head, "incomes")) g.py.reset();
        closing |= g.cy.value_or(0) != 0;
        opening |= g.py.value_or(0) != 0;
        if (g.cy.value_or(0) != 0 || g.py.value_or(0) != 0) ledgers.push_back(g);
    });
    if (!ledgers.empty()) {
        set.kind = "Tally masters";
        addLedgers(set, ledgers);
        set.addProfit = closing;
        if (!closing && opening) set.notes.push_back("This file has opening balances only, so it fills the previous year. For this year's figures, export the Trial Balance from Tally.");
        return set;
    }

    // Reports: names and amounts follow each other
    vector<Ledger> rows;
    bool trial = false, profit = false, sheet = false;
    std::function<void(const Xml&)> walk = [&](const Xml& n) {
        if (n.name == "DSPDISPNAME") { Ledger g; g.name = trim(n.all()); rows.push_back(g); return; }
        if (rows.empty()) { for (auto& k : n.kids) walk(*k); return; }
        Ledger& r = rows.back();
        auto set2 = [&](const Xml& x, int sign) { auto v = tallyAmount(x.all()); if (!v || *v == 0) return; Dec w = sign < 0 ? -std::llabs(*v) : sign > 0 ? std::llabs(*v) : *v; r.cy = r.cy.value_or(0) + w; };
        if (n.name == "DSPCLDRAMTA") { trial = true; set2(n, -1); return; }
        if (n.name == "DSPCLCRAMTA") { trial = true; set2(n, 1); return; }
        if (n.name == "BSMAINAMT") { sheet = true; if (!r.cy) set2(n, 0); return; }
        if (n.name == "BSSUBAMT") { if (!r.cy) { set2(n, 0); r.indent = 1; } return; }
        if (n.name == "PLSUBAMT") { profit = true; if (!r.cy) { set2(n, 0); r.indent = 1; } return; }
        for (auto& k : n.kids) walk(*k);
    };
    walk(*doc);
    vector<Ledger> clean;
    for (Ledger& r : rows) {
        string n = normal(r.name);
        if (starts(n, "total") || starts(n, "grand total") || starts(n, "gross profit") || starts(n, "gross loss") || starts(n, "nett ") || starts(n, "net profit") || starts(n, "net loss") || n == "cost of sales" || n == "income statement" || n == "trading account") continue;
        // The profit and loss report shows closing stock as a deduction from the costs.
        clean.push_back(r);
    }
    if (clean.empty()) throw Fail("No ledgers or balances were found in this Tally file. In TallyPrime open the Trial Balance, press Alt+F5 for the detailed view, then Alt+E > Current and choose Excel or XML.");
    set.kind = trial ? "Tally trial balance" : profit ? "Tally profit and loss account" : sheet ? "Tally balance sheet" : "Tally report";
    addLedgers(set, onlyLedgers(clean));
    set.addProfit = trial;
    bool groups = false;
    for (const Found& f : set.rows) if (knownGroup(f.label)) groups = true;
    if (groups) set.notes.push_back("Tally gave totals of whole groups. For exact heads press Alt+F5 (detailed) in the report before you export it.");
    return set;
}

} // namespace aoc
