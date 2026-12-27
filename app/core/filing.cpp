#include "filing.h"

#include "json.h"
#include "zip.h"

#include <algorithm>
#include <cmath>
#include <cstring>

namespace aoc {

const vector<string>& Filing::statuses() {
    static const vector<string> s = { "Draft", "Ready", "Uploaded", "Filed" };
    return s;
}

Filing::Filing() : id(randomId()), updated(nowMillis()) {}

string Filing::company() const { string n = get("co.name"); return n.empty() ? "Unnamed company" : n; }

string Filing::year() const {
    auto to = date("fy.to");
    if (!to) return "Year not set";
    char b[24];
    snprintf(b, sizeof b, "FY %d-%02d", to->y - 1, to->y % 100);
    return b;
}

string Filing::get(string_view key) const { auto h = values.find(key); return h == values.end() ? "" : h->second; }

void Filing::set(const string& key, const string& value, const string& source) {
    string v = trim(value);
    if (v.empty()) { values.erase(key); sources.erase(key); unconfirmed.erase(key); return; }
    values[key] = v;
    if (source.empty()) sources.erase(key); else sources[key] = source;
}

bool Filing::isEmpty() const {
    for (auto& v : values) if (!starts(v.first, "fy.")) return false;
    return true;
}

optional<Dec> Filing::amount(const string& cellKey) const {
    const Col* col = nullptr;
    const Row* row = Form::get().find(cellKey, &col);
    if (!row || !row->isTotal()) return num::parse(get(cellKey));
    if (col->suffix == "why") return {};
    Dec total = 0;
    bool any = false;
    for (auto& part : row->sum) {
        string key = part.second + (col->suffix.empty() ? "" : "." + col->suffix);
        auto v = amount(key);
        if (!v) continue;
        any = true;
        total += part.first * *v;
    }
    return any ? optional<Dec>(total) : optional<Dec>();
}

string Filing::output(const string& cellKey) const {
    const Row* row = Form::get().find(cellKey);
    if (!row || !row->isTotal()) return get(cellKey);
    auto v = amount(cellKey);
    return v ? num::raw(*v) : "";
}

vector<string> Filing::emptyAmounts() const {
    vector<string> r;
    for (auto& row : Form::get().rows) for (const Col& c : row->cols) if (row->zeroIfNone(c) && get(row->cellKey(c)).empty()) r.push_back(row->cellKey(c));
    return r;
}

Filing Filing::nextYear() const {
    Filing n;
    const string from = "Last year's filing";
    const Form& form = Form::get();
    for (const char* id : { "company", "other" })
        for (const Row* r : form.section(id)->rows)
            if (!starts(r->key, "bd.") && !starts(r->key, "fy.")) for (const Col& c : r->cols) n.set(r->cellKey(c), get(r->cellKey(c)), from);
    for (const char* key : { "sign", "brsign" })
        for (int i = 1; form.row(string(key) + "." + std::to_string(i)); i++)
            for (const char* c : { "id", "name", "role" }) { string k = string(key) + "." + std::to_string(i) + "." + c; n.set(k, get(k), from); }
    for (auto& r : form.rows) if (r->isYear() && !r->isTotal()) n.set(r->key + ".py", get(r->key + ".cy"), from);
    for (const char* kind : { "eq", "pr" })
        for (const Col& c : form.row(string(kind) + ".open")->cols) n.set(string(kind) + ".open." + c.suffix, output(string(kind) + ".close." + c.suffix), from);
    if (auto to = date("fy.to")) {
        n.set("fy.pfrom", get("fy.from"));
        n.set("fy.pto", get("fy.to"));
        n.set("fy.from", dates::show(dates::addDays(*to, 1)));
        n.set("fy.to", dates::show(dates::addDays(dates::addMonths(dates::addDays(*to, 1), 12), -1)));
    }
    for (const char* k : { "dec.role", "dec.id", "dec.pro", "dec.pro_type", "dec.pro_mem", "dec.pro_cop" }) n.set(k, get(k), from);
    return n;
}

vector<string> Filing::workOut() {
    vector<string> done;
    auto put = [&](const string& key, optional<Dec> v, const string& why) {
        if (!v || !get(key).empty()) return;
        set(key, num::raw(*v), "Worked out: " + why);
        done.push_back(key);
    };
    auto text = [&](const string& key, const string& v, const string& why) {
        if (v.empty() || !get(key).empty()) return;
        set(key, v, "Worked out: " + why);
        done.push_back(key);
    };
    if (auto from = date("fy.from")) {
        text("fy.pto", dates::show(dates::addDays(*from, -1)), "the day before this year starts");
        text("fy.pfrom", dates::show(dates::addMonths(*from, -12)), "a year before this year starts. Change it if the company is younger.");
    }
    if (auto to = date("fy.to")) if (get("agm.held") == "Yes") text("agm.due", dates::show(dates::addDays(dates::addMonths(dates::addDays(*to, 1), 6), -1)), "6 months after the year ends. A first AGM has 9 months.");
    put("p.depr", amount("pl.depr.cy"), "depreciation in profit and loss");
    if (amount("bs.share_capital.cy")) put("p.networth", zero("bs.share_capital.cy") + zero("bs.reserves.cy") + zero("bs.warrants.cy"), "share capital plus reserves. Leave out revaluation and amalgamation reserves by hand.");
    for (const char* y : { ".cy", ".py" }) {
        bool blank = true;
        for (const char* k : { "be.secured", "be.unsecured", "be.doubtful", "be.prov" }) if (zero(string(k) + y) != 0) blank = false;
        if (blank && amount(string("bs.receivables") + y)) {
            if (get(string("be.unsecured") + y) == "0") set(string("be.unsecured") + y, "");
            put(string("be.unsecured") + y, amount(string("bs.receivables") + y), "all trade receivables, taken as unsecured and good");
        }
    }
    bool prefs = false;
    for (auto& v : values) if (starts(v.first, "pr.") && num::parse(v.second).value_or(0) != 0) prefs = true;
    if (!prefs) if (auto capital = amount("bs.share_capital.py")) {
        put("eq.open.paid", capital, "share capital at the end of last year");
        put("eq.open.nominal", capital, "share capital at the end of last year, if fully paid");
    }
    Dec shares = zero("eq.close.shares");
    if (shares > 0 && shares == zero("eq.open.shares") && zero("pl.extra.cy") == 0) if (auto profit = amount("pl.profit.cy")) {
        double eps = (double)(*profit) / (double)shares;
        for (const char* k : { "pl.eps_b1.cy", "pl.eps_d1.cy" }) put(k, num::fromDouble(std::round(eps * 100) / 100), "profit divided by the number of shares");
    }
    for (const char* y : { ".cy", ".py" }) if (zero(string("pl.extra") + y) == 0) {
        put(string("pl.eps_b2") + y, amount(string("pl.eps_b1") + y), "same as before extraordinary items, because there are none");
        put(string("pl.eps_d2") + y, amount(string("pl.eps_d1") + y), "same as before extraordinary items, because there are none");
    }
    put("q.eps_b", amount("pl.eps_b2.cy"), "earnings per share in profit and loss");
    put("q.eps_d", amount("pl.eps_d2.cy"), "earnings per share in profit and loss");
    if (amount("pl.revenue.cy") && zero("pl.revenue.cy") == 0) put("prod.count", 0, "there is no revenue");
    return done;
}

// Saving

static string object(const std::map<string, string, std::less<>>& m) {
    string s = "{";
    for (auto& v : m) s += (s.size() > 1 ? "," : "") + quoteJson(v.first) + ":" + quoteJson(v.second);
    return s + "}";
}

string Filing::toJson() const {
    string list = "[";
    for (auto& k : unconfirmed) list += (list.size() > 1 ? "," : "") + quoteJson(k);
    return "{\"Id\":" + quoteJson(id) + ",\"Status\":" + quoteJson(status) + ",\"Srn\":" + quoteJson(srn) + ",\"Updated\":\"\\/Date(" + std::to_string(updated) + ")\\/\",\"Values\":" + object(values) +
        ",\"Sources\":" + object(sources) + ",\"Stated\":" + object(stated) + ",\"Unconfirmed\":" + list + "]}";
}

/// Changes made to the form definition since version 1.
static void upgrade(Filing& f) {
    if (f.get("p.reissued") == "No") f.set("p.reissued", "0", f.sources.count("p.reissued") ? f.sources["p.reissued"] : "");
    for (const char* k : { "q.inc_fc", "q.exp_fc" }) { f.values.erase(k); f.sources.erase(k); }
}

Filing Filing::fromJson(const string& text) {
    Json j = Json::parse(starts(text, "\xEF\xBB\xBF") ? text.substr(3) : text);
    const Json* v = j.get("Values");
    Filing f;
    f.id = j.str("Id");
    if (f.id.size() != 32 || f.id.find_first_not_of("0123456789abcdef") != string::npos || !v || v->kind != Json::Object) throw Fail("This is not a saved filing.");
    f.status = j.str("Status");
    if (std::find(statuses().begin(), statuses().end(), f.status) == statuses().end()) f.status = "Draft";
    f.srn = j.str("Srn");
    f.updated = 0;
    for (char c : j.str("Updated")) if (isDigit(c)) f.updated = f.updated * 10 + (c - '0'); else if (f.updated) break;
    for (auto& x : v->fields) if (!x.second.text.empty()) f.values[x.first] = x.second.text;
    if (const Json* s = j.get("Sources")) for (auto& x : s->fields) f.sources[x.first] = x.second.text;
    if (const Json* s = j.get("Stated")) for (auto& x : s->fields) f.stated[x.first] = x.second.text;
    if (const Json* s = j.get("Unconfirmed")) for (auto& x : s->items) f.unconfirmed.insert(x.text);
    upgrade(f);
    return f;
}

Store::Store(const string& where) : root(where) { for (const char* d : { "filings", "ledgers", "templates" }) makeFolder(joinPath(root, d)); }

vector<Filing> Store::all() {
    unreadable.clear();
    vector<Filing> list;
    string dir = joinPath(root, "filings");
    for (const string& name : filesIn(dir, ".json")) {
        try { list.push_back(Filing::fromJson(readFile(joinPath(dir, name)))); }
        catch (const std::exception&) { unreadable.push_back(name); }
    }
    std::sort(list.begin(), list.end(), [](const Filing& a, const Filing& b) { string x = lower(a.company()), y = lower(b.company()); return x != y ? x < y : a.year() > b.year(); });
    return list;
}

void Store::save(Filing& f) {
    f.updated = nowMillis();
    writeSafely(joinPath(joinPath(root, "filings"), f.id + ".json"), f.toJson());
}

void Store::remove(const Filing& f) {
    makeFolder(joinPath(root, "deleted"));
    string from = joinPath(joinPath(root, "filings"), f.id + ".json");
    if (fileExists(from)) moveFile(from, joinPath(joinPath(root, "deleted"), f.id + ".json"));
}

static string safe(const string& name) {
    string r;
    for (char c : name) r += isAlnum(c) ? c : '_';
    return r.empty() ? "unnamed" : r;
}

string Store::who(const Filing& f) { string cin = f.get("co.cin"); return cin.empty() ? f.id : cin; }

Store::Map Store::load(const string& folder, const string& name) const {
    Map m;
    string path = joinPath(joinPath(root, folder), safe(name) + ".json");
    if (!fileExists(path)) return m;
    try { Json j = Json::parse(readFile(path)); for (auto& f : j.fields) m[f.first] = f.second.text; } catch (const std::exception&) {}
    return m;
}

void Store::store(const string& folder, const string& name, const Map& m) const {
    std::map<string, string, std::less<>> copy(m.begin(), m.end());
    writeSafely(joinPath(joinPath(root, folder), safe(name) + ".json"), object(copy));
}

string Store::option(const string& name) const {
    string path = joinPath(root, name + ".txt");
    try { return fileExists(path) ? readFile(path) : ""; } catch (const Fail&) { return ""; }
}

void Store::setOption(const string& name, const string& value) const {
    string path = joinPath(root, name + ".txt");
    if (value.empty()) removeFile(path); else writeSafely(path, value);
}

void Store::backup(const string& path) const {
    vector<std::pair<string, string>> parts;
    for (const char* dir : { "filings", "ledgers", "templates" })
        for (const string& name : filesIn(joinPath(root, dir), ".json")) parts.emplace_back(string(dir) + "/" + name, readFile(joinPath(joinPath(root, dir), name)));
    writeSafely(path, Zip::make(parts));
}

int Store::restore(const string& path) {
    Zip zip(readFile(path));
    std::map<string, int64_t> here;
    for (const Filing& f : all()) here[f.id] = f.updated;
    int count = 0;
    for (const Zip::Entry& e : zip.entries) {
        size_t slash = e.name.find('/');
        if (slash == string::npos || !ends(e.name, ".json")) continue;
        string dir = e.name.substr(0, slash), name = e.name.substr(slash + 1, e.name.size() - slash - 6);
        if ((dir != "filings" && dir != "ledgers" && dir != "templates") || safe(name) != name) continue;
        string target = joinPath(joinPath(root, dir), name + ".json"), text = zip.read(e);
        if (dir == "filings") {
            try {
                Filing f = Filing::fromJson(text);
                if (f.id != name || (here.count(f.id) && here[f.id] >= f.updated)) continue;
            } catch (const Fail&) { continue; }
            count++;
        } else if (fileExists(target)) continue;
        writeSafely(target, text);
    }
    return count;
}

string fileNameFor(const Filing& f, const string& ending) {
    string name;
    for (char c : f.company()) name += strchr("\\/:*?\"<>|", c) || (unsigned char)c < 32 ? ' ' : c;
    name = squeeze(name);
    while (name.size() > 60) { do name.pop_back(); while (!name.empty() && ((unsigned char)name.back() & 0xC0) == 0x80); }
    return "AOC-4 " + trim(name) + " " + replaceAll(f.year(), "FY ", "") + ending;
}

} // namespace aoc
