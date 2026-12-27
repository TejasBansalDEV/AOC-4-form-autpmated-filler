#include "excel.h"
#include "draw.h"
#include "../core/xml.h"
#include "../core/zip.h"
#include "../read/crypt.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>

namespace aoc {

string layoutId(const Book& book) {
    static const std::set<string> labels = [] { std::set<string> s; for (auto& r : Form::get().rows) s.insert(normal(r->label)); return s; }();
    string all;
    for (const Sheet& s : book.sheets) {
        all += s.name + "\n";
        for (auto& c : s.cells) { string n = normal(c.second.text); if (labels.count(n)) all += colName(c.first.second) + std::to_string(c.first.first) + "=" + n + "\n"; }
    }
    string hash = crypt::sha256(all), r;
    for (int i = 0; i < 12; i++) { char b[4]; snprintf(b, sizeof b, "%02x", (unsigned char)hash[i]); r += b; }
    return r;
}

namespace {

using Spot = std::pair<const Sheet*, std::pair<int, int>>;
using Spots = std::map<string, Spot>;

string address(std::pair<int, int> at) { return colName(at.second) + std::to_string(at.first); }

struct RowNames { string label, inner; vector<string> aliases; };

double score(const string& label, const RowNames& r) {
    double s = alike(label, r.label);
    if (!r.inner.empty()) s = std::max(s, 0.95 * alike(label, r.inner));
    for (const string& a : r.aliases) s = std::max(s, 0.97 * alike(label, a));
    return s >= 0.75 ? s : 0;
}

bool isAnswer(const string& text) {
    string s = lower(text);
    return s == "yes" || s == "no" || s == "not applicable" || s == "select" || s == "dd/mm/yyyy" || (starts(s, "--") && ends(s, "--") && s.size() >= 4) || (!s.empty() && isDigit(s[0]));
}

bool headerFits(const Sheet& sheet, std::pair<int, int> cell, const Col& col) {
    if (col.suffix.empty()) return false;
    for (int r = cell.first - 1; r > 0 && r >= cell.first - 80; r--) {
        const Sheet::Area* area = sheet.mergeAt(r, cell.second);
        const Cell* h = area ? sheet.at((*area)[0], (*area)[1]) : sheet.at(r, cell.second);
        if (!h || h->number || h->text.size() < 3) continue;
        string t = lower(h->text);
        if (col.suffix == "cy") { if (has(t, "current")) return true; if (has(t, "previous")) return false; }
        else if (col.suffix == "py") { if (has(t, "reason")) return false; if (has(t, "previous")) return true; if (has(t, "current")) return false; }
        else if (alike(normal(t), normal(col.label)) >= 0.75) return true;
    }
    return false;
}

void targets(const Sheet& sheet, int lastCol, std::pair<int, int> label, const Row& row, Spots& spots) {
    const Sheet::Area* merge = sheet.mergeAt(label.first, label.second);
    int col = (merge ? (*merge)[3] : label.second) + 1, last = std::max(col + 12, lastCol);
    vector<std::pair<int, int>> free;
    for (; col <= last && free.size() < 24; col++) {
        const Sheet::Area* area = sheet.mergeAt(label.first, col);
        if (area && ((*area)[1] != col || (*area)[0] != label.first)) continue;
        const Cell* c = sheet.at(label.first, col);
        Cell none;
        if (!c) c = &none;
        if (c->formula || (sheet.guarded && c->locked)) continue;
        if (!c->text.empty() && !c->number && !c->date && !isAnswer(c->text)) { if (free.empty() && row.cols.size() == 1) continue; break; }
        free.push_back({ label.first, col });
    }
    bool headed = false;
    for (const Col& c : row.cols) for (auto& x : free) headed |= headerFits(sheet, x, c);
    for (size_t i = 0; i < row.cols.size(); i++) {
        auto fits = std::find_if(free.begin(), free.end(), [&](auto& c) { return headerFits(sheet, c, row.cols[i]); });
        optional<std::pair<int, int>> at;
        if (fits != free.end()) at = *fits;
        else if (i < free.size() && !headed) at = free[i];
        if (at) spots.emplace(row.cellKey(row.cols[i]), Spot{ &sheet, *at });
    }
}

void align(const Sheet& sheet, Spots& spots) {
    const Form& form = Form::get();
    static const vector<RowNames> names = [] {
        vector<RowNames> v;
        for (auto& r : Form::get().rows) {
            RowNames n{ normal(r->label), "", {} };
            size_t colon = r->label.find(": ");
            if (colon != string::npos) n.inner = normal(r->label.substr(colon + 2));
            for (const string& a : r->aliases) n.aliases.push_back(normal(starts(a, "~") ? a.substr(1) : a));
            v.push_back(n);
        }
        return v;
    }();
    struct Label { std::pair<int, int> at; string text; const vector<float>* score; };
    vector<Label> labels;
    std::map<string, vector<float>> cache;
    int lastCol = 0;
    for (auto& c : sheet.cells) {
        lastCol = std::max(lastCol, c.first.second);
        if (c.second.number || c.second.text.size() <= 2 || c.second.text.size() >= 260) continue;
        string n = normal(c.second.text);
        if (n.size() <= 2) continue;
        auto& s = cache[n];
        if (s.empty()) for (const RowNames& r : names) s.push_back((float)score(n, r));
        labels.push_back({ c.first, n, &s });
    }
    size_t n = labels.size(), m = names.size();
    if (!n || n > 20000) return;
    vector<vector<float>> best(n + 1, vector<float>(m + 1, 0));
    for (size_t i = n; i-- > 0;) for (size_t j = m; j-- > 0;) {
        float v = std::max(best[i + 1][j], best[i][j + 1]), s = (*labels[i].score)[j];
        if (s > 0) v = std::max(v, best[i + 1][j + 1] + s);
        best[i][j] = v;
    }
    std::set<size_t> usedLabels, usedRows;
    for (size_t i = 0, j = 0; i < n && j < m;) {
        float s = (*labels[i].score)[j];
        if (s > 0 && std::fabs(best[i][j] - (best[i + 1][j + 1] + s)) < 1e-4) { targets(sheet, lastCol, labels[i].at, *form.rows[j], spots); usedLabels.insert(i); usedRows.insert(j); i++; j++; }
        else if (best[i + 1][j] >= best[i][j + 1]) i++;
        else j++;
    }
    // Parts of the form can come in another order. A label that fits exactly one row still finds its place.
    std::map<string, int> times;
    for (const Label& l : labels) times[l.text]++;
    for (size_t i = 0; i < n; i++) {
        if (usedLabels.count(i) || times[labels[i].text] > 1) continue;
        vector<size_t> fits;
        for (size_t j = 0; j < m; j++) if ((*labels[i].score)[j] >= 0.94f) fits.push_back(j);
        if (fits.size() == 1 && usedRows.insert(fits[0]).second) targets(sheet, lastCol, labels[i].at, *form.rows[fits[0]], spots);
    }
}

const Sheet* named(const Book& book, const string& name) { for (const Sheet& s : book.sheets) if (s.name == name) return &s; return nullptr; }

string plain(Dec v) { return num::raw(v); }

} // namespace

string cellNow(const Book& book, const string& sheet, const string& cell) {
    int row, col;
    const Sheet* s = named(book, sheet);
    if (!s || !parseRef(cell, row, col)) return "";
    const Cell* c = s->at(row, col);
    return !c ? "" : c->formula ? "(formula)" : c->text;
}

vector<Place> suggestPlaces(const Book& book, const Filing& f, const Store::Map& saved) {
    Spots spots;
    for (const Sheet& s : book.sheets) if (!s.hidden) align(s, spots);
    vector<Place> list;
    const Form& form = Form::get();
    for (auto& r : form.rows) for (const Col& c : r->cols) {
        Place p;
        p.key = r->cellKey(c);
        p.label = form.labelOf(p.key);
        p.value = f.output(p.key);
        auto known = saved.find(p.key);
        auto spot = spots.find(p.key);
        if (known != saved.end()) {
            p.saved = true;
            size_t bang = known->second.rfind('!');
            if (bang != string::npos && bang > 0) { p.sheet = known->second.substr(0, bang); p.cell = known->second.substr(bang + 1); }
        }
        else if (spot != spots.end()) { p.sheet = spot->second.first->name; p.cell = address(spot->second.second); }
        p.now = cellNow(book, p.sheet, p.cell);
        list.push_back(p);
    }
    return list;
}

string patchBook(const string& bytes, const std::map<string, std::map<std::pair<int, int>, NewValue>>& bySheet) {
    Book book = readXlsx(bytes);
    Zip zip(bytes);
    std::map<string, string> changed;
    for (auto& one : bySheet) {
        const Sheet* sheet = named(book, one.first);
        if (!sheet) throw Fail("The file has no sheet called " + one.first + ".");
        string text = zip.read(sheet->part);
        auto doc = Xml::parse(text);
        const Xml* data = doc->kid("sheetData");
        if (!data) throw Fail("The sheet " + one.first + " is damaged.");
        // The elements can have a prefix, as in <x:c>.
        string tag = text.substr(data->from + 1, 40), prefix = tag.substr(0, tag.find("sheetData"));
        struct Edit { size_t from, to; string text; };
        vector<Edit> edits;
        std::map<int, std::map<int, const NewValue*>> rows;
        for (auto& v : one.second) rows[v.first.first][v.first.second] = &v.second;
        auto cell = [&](int row, int col, const NewValue& v, const Xml* old) {
            string at = colName(col) + std::to_string(row), s = "<" + prefix + "c r=\"" + at + "\"";
            if (old) for (auto& a : old->attrs) if (a.first != "r" && a.first != "t") s += " " + a.first + "=\"" + escapeXml(a.second) + "\"";
            const Cell* known = sheet->at(row, col);
            string value;
            if (v.date && known && known->date) value = std::to_string((long long)excelSerial(*v.date, book.date1904));
            else if (v.number && !v.date) value = plain(*v.number);
            if (!value.empty()) return s + "><" + prefix + "v>" + value + "</" + prefix + "v></" + prefix + "c>";
            string t = v.date ? dates::show(*v.date) : cleanXml(v.text);
            return s + " t=\"inlineStr\"><" + prefix + "is><" + prefix + "t xml:space=\"preserve\">" + escapeXml(t) + "</" + prefix + "t></" + prefix + "is></" + prefix + "c>";
        };
        string added;       // rows behind the last one
        for (auto& r : rows) {
            const Xml *own = nullptr, *next = nullptr;
            for (auto& k : data->kids) { if (k->name != "row") continue; int n = atoi(k->attr("r").c_str()); if (n == r.first) own = k.get(); else if (n > r.first && !next) next = k.get(); }
            if (!own || !own->innerFrom) {
                string line = "<" + prefix + "row r=\"" + std::to_string(r.first) + "\"";
                if (own) for (auto& a : own->attrs) if (a.first != "r") line += " " + a.first + "=\"" + escapeXml(a.second) + "\"";
                line += ">";
                for (auto& c : r.second) line += cell(r.first, c.first, *c.second, nullptr);
                line += "</" + prefix + "row>";
                if (own) edits.push_back({ own->from, own->to, line });
                else if (next) edits.push_back({ next->from, next->from, line });
                else added += line;
                continue;
            }
            size_t end = text.rfind("</", own->to - 1);
            for (auto& c : r.second) {
                const Xml *old = nullptr, *after = nullptr;
                for (auto& k : own->kids) { int kr, kc; if (k->name != "c" || !parseRef(k->attr("r"), kr, kc)) continue; if (kc == c.first) old = k.get(); else if (kc > c.first && !after) after = k.get(); }
                if (old) edits.push_back({ old->from, old->to, cell(r.first, c.first, *c.second, old) });
                else { size_t at = after ? after->from : end; edits.push_back({ at, at, cell(r.first, c.first, *c.second, nullptr) }); }
            }
        }
        if (!added.empty()) {
            if (data->innerFrom) { size_t end = text.rfind("</", data->to - 1); edits.push_back({ end, end, added }); }
            else edits.push_back({ data->from, data->to, "<" + prefix + "sheetData>" + added + "</" + prefix + "sheetData>" });
        }
        std::stable_sort(edits.begin(), edits.end(), [](const Edit& a, const Edit& b) { return a.from != b.from ? a.from < b.from : (a.to == a.from) > (b.to == b.from); });
        string out;
        size_t at = 0;
        for (const Edit& e : edits) { out.append(text, at, e.from - at); out += e.text; at = e.to; }
        out.append(text, at, string::npos);
        changed[sheet->part] = out;
    }
    // Excel works out all formulas when it opens the file.
    string wb = zip.read("xl/workbook.xml");
    auto doc = Xml::parse(wb);
    if (auto calc = doc->find("calcPr"); !calc.empty() && calc[0]->attr("fullCalcOnLoad").empty()) {
        size_t at = calc[0]->from + 1;
        while (at < wb.size() && !isSpace(wb[at]) && wb[at] != '/' && wb[at] != '>') at++;
        changed["xl/workbook.xml"] = wb.substr(0, at) + " fullCalcOnLoad=\"1\"" + wb.substr(at);
    }
    return zip.with(changed);
}

FillResult fillBook(const string& source, const string& target, const vector<Place>& places) {
    if (samePath(source, target)) throw Fail("Save the filled form under a new name, so the blank one stays blank.");
    string bytes = readFile(source);
    if (!Zip::looksLike(bytes)) throw Fail("Only .xlsx and .xlsm files can be filled. Open the file in Excel and save it as .xlsx first.");
    Book book = readXlsx(bytes);
    FillResult result;
    std::map<string, std::map<std::pair<int, int>, NewValue>> work;
    std::map<string, string> taken;
    for (const Place& p : places) {
        if (p.value.empty()) continue;
        const Col* col = nullptr;
        const Row* row = Form::get().find(p.key, &col);
        const Sheet* sheet = named(book, p.sheet);
        int r, c;
        if (!row) continue;
        auto skip = [&](const string& why) { result.skipped.push_back(p.label + ": " + why); };
        if (!sheet || !parseRef(p.cell, r, c)) { if (!row->isTotal()) skip("no cell chosen"); continue; }
        if (const Sheet::Area* area = sheet->mergeAt(r, c)) { r = (*area)[0]; c = (*area)[1]; }
        const Cell* now = sheet->at(r, c);
        string at = colName(c) + std::to_string(r);
        if (now && now->formula) { if (!row->isTotal()) skip(at + " holds a formula"); continue; }
        if (sheet->guarded && (!now || now->locked)) { skip(at + " is locked"); continue; }
        auto other = taken.emplace(sheet->name + "!" + at, p.label);
        if (!other.second) { skip(at + " is already used by " + other.first->second); continue; }
        NewValue v;
        v.text = p.value;
        if (col->type == "date") v.date = dates::parse(p.value); else if (col->number()) v.number = num::parse(p.value);
        work[sheet->name][{ r, c }] = v;
        result.written++;
    }
    if (!result.written) throw Fail("No value has a cell to go to, so nothing was written.");
    string done = patchBook(bytes, work);
    // Read the finished file again. Nothing is saved when a value is not where it should be.
    Book again = readXlsx(done);
    for (auto& s : work) for (auto& v : s.second) {
        const Sheet* sheet = named(again, s.first);
        const Cell* c = sheet ? sheet->at(v.first.first, v.first.second) : nullptr;
        bool ok = c && (v.second.date ? c->text == dates::show(*v.second.date) : v.second.number ? c->date || c->number == v.second.number : c->text == cleanXml(v.second.text));
        if (!ok) throw Fail("Cell " + s.first + "!" + address(v.first) + " did not come out right, so the filled file was not saved.");
    }
    writeFile(target, done);
    return result;
}

vector<WebItem> forWebsite(const Filing& f) {
    vector<WebItem> list;
    for (auto& r : Form::get().rows) {
        if (r->automatic || starts(r->key, "old.") || !f.applies(*r)) continue;
        for (const Col& c : r->cols) {
            string key = r->cellKey(c), value = f.output(key);
            if (value.empty() || ((starts(r->key, "sign.") || starts(r->key, "brsign.")) && c.suffix == "name")) continue;
            list.push_back({ r->section->title, (r->no.empty() ? "" : r->no + "  ") + Form::get().labelOf(key), key, value, r->isTotal() });
        }
    }
    return list;
}

string valuesBook(const Filing& f) {
    static const string head = "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>", pkg = "http://schemas.openxmlformats.org/package/2006/", type = "application/vnd.openxmlformats-officedocument.spreadsheetml.", ns = "http://schemas.openxmlformats.org/spreadsheetml/2006/main", rel = "http://schemas.openxmlformats.org/officeDocument/2006/relationships";
    string s = head + "<worksheet xmlns=\"" + ns + "\"><sheetViews><sheetView workbookViewId=\"0\"><pane ySplit=\"1\" topLeftCell=\"A2\" activePane=\"bottomLeft\" state=\"frozen\"/></sheetView></sheetViews><cols>";
    int widths[] = { 10, 62, 26, 22, 44 };
    for (int i = 0; i < 5; i++) s += "<col min=\"" + std::to_string(i + 1) + "\" max=\"" + std::to_string(i + 1) + "\" width=\"" + std::to_string(widths[i]) + "\" customWidth=\"1\"/>";
    s += "</cols><sheetData>";
    int line = 0;
    auto put = [&](const vector<string>& cells, bool bold, const Col* a = nullptr, const Col* b = nullptr) {
        string at = std::to_string(++line);
        s += "<row r=\"" + at + "\">";
        for (size_t c = 0; c < cells.size(); c++) {
            if (cells[c].empty()) continue;
            const Col* col = c == 2 ? a : c == 3 ? b : nullptr;
            auto v = col && col->number() ? num::parse(cells[c]) : optional<Dec>();
            string ref = colName((int)c + 1) + at;
            if (v) s += "<c r=\"" + ref + "\" s=\"" + (bold ? "3" : "2") + "\"><v>" + num::raw(*v) + "</v></c>";
            else s += "<c r=\"" + ref + "\" s=\"" + (bold ? "1" : "0") + "\" t=\"inlineStr\"><is><t xml:space=\"preserve\">" + escapeXml(cleanXml(cells[c])) + "</t></is></c>";
        }
        s += "</row>";
    };
    put({ "No.", "Field", "Current year / value", "Previous year", "Source" }, true);
    auto source = [&](const string& key) { auto i = f.sources.find(key); return i == f.sources.end() ? string() : i->second; };
    for (auto& section : Form::get().sections) {
        if (section->id == "old") continue;
        line++;
        put({ "", upper(section->title) }, true);
        for (const Row* r : section->rows) {
            if (r->cols.size() > 1 && !r->isYear()) {
                for (const Col& c : r->cols) if (string v = f.output(r->cellKey(c)); !v.empty()) put({ r->no, r->fullLabel() + " - " + c.label, v, "", source(r->cellKey(c)) }, r->isTotal(), &c);
                continue;
            }
            if (!f.applies(*r)) continue;
            put({ r->no, r->fullLabel(), f.output(r->cellKey(r->cols[0])), r->isYear() ? f.output(r->key + ".py") : "", source(r->cellKey(r->cols[0])) }, r->isTotal(), &r->cols[0], r->isYear() ? &r->cols[1] : nullptr);
        }
    }
    s += "</sheetData></worksheet>";
    return Zip::make({
        { "[Content_Types].xml", head + "<Types xmlns=\"" + pkg + "content-types\"><Default Extension=\"rels\" ContentType=\"application/vnd.openxmlformats-package.relationships+xml\"/><Default Extension=\"xml\" ContentType=\"application/xml\"/><Override PartName=\"/xl/workbook.xml\" ContentType=\"" + type + "sheet.main+xml\"/><Override PartName=\"/xl/worksheets/sheet1.xml\" ContentType=\"" + type + "worksheet+xml\"/><Override PartName=\"/xl/styles.xml\" ContentType=\"" + type + "styles+xml\"/></Types>" },
        { "_rels/.rels", head + "<Relationships xmlns=\"" + pkg + "relationships\"><Relationship Id=\"rId1\" Type=\"" + rel + "/officeDocument\" Target=\"xl/workbook.xml\"/></Relationships>" },
        { "xl/workbook.xml", head + "<workbook xmlns=\"" + ns + "\" xmlns:r=\"" + rel + "\"><sheets><sheet name=\"AOC-4\" sheetId=\"1\" r:id=\"rId1\"/></sheets></workbook>" },
        { "xl/_rels/workbook.xml.rels", head + "<Relationships xmlns=\"" + pkg + "relationships\"><Relationship Id=\"rId1\" Type=\"" + rel + "/worksheet\" Target=\"worksheets/sheet1.xml\"/><Relationship Id=\"rId2\" Type=\"" + rel + "/styles\" Target=\"styles.xml\"/></Relationships>" },
        { "xl/styles.xml", head + "<styleSheet xmlns=\"" + ns + "\"><fonts count=\"2\"><font><sz val=\"11\"/><name val=\"Calibri\"/></font><font><b/><sz val=\"11\"/><name val=\"Calibri\"/></font></fonts><fills count=\"2\"><fill><patternFill patternType=\"none\"/></fill><fill><patternFill patternType=\"gray125\"/></fill></fills><borders count=\"1\"><border/></borders><cellStyleXfs count=\"1\"><xf/></cellStyleXfs><cellXfs count=\"4\"><xf applyAlignment=\"1\"><alignment wrapText=\"1\" vertical=\"top\"/></xf><xf fontId=\"1\" applyFont=\"1\"/><xf numFmtId=\"4\" applyNumberFormat=\"1\"/><xf numFmtId=\"4\" fontId=\"1\" applyNumberFormat=\"1\" applyFont=\"1\"/></cellXfs></styleSheet>" },
        { "xl/worksheets/sheet1.xml", s }
    });
}

} // namespace aoc
