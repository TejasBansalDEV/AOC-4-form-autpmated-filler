#include "book.h"
#include "../core/xml.h"
#include "../core/zip.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>

namespace aoc {

string colName(int col) {
    string s;
    for (; col > 0; col = (col - 1) / 26) s.insert(s.begin(), (char)('A' + (col - 1) % 26));
    return s;
}

bool parseRef(string_view s, int& row, int& col) {
    string t = upper(trim(s));
    size_t i = 0;
    row = col = 0;
    if (i < t.size() && t[i] == '$') i++;
    size_t a = i;
    while (i < t.size() && t[i] >= 'A' && t[i] <= 'Z' && i - a < 3) col = col * 26 + (t[i++] - 'A' + 1);
    if (i == a) return false;
    if (i < t.size() && t[i] == '$') i++;
    a = i;
    while (i < t.size() && isDigit(t[i]) && i - a < 7) row = row * 10 + (t[i++] - '0');
    return i > a && i == t.size() && row >= 1 && row <= 1048576 && col <= 16384;
}

Date excelDate(double serial, bool date1904) { return dates::addDays({ 1899, 12, 30 }, (int)std::floor(serial) + (date1904 ? 1462 : 0)); }
double excelSerial(const Date& d, bool date1904) { return (double)(dates::days(d) - dates::days({ 1899, 12, 30 })) - (date1904 ? 1462 : 0); }

static void putNumber(Cell& c, double v, bool date1904) {
    if (!std::isfinite(v)) return;
    if (c.date && v > 0 && v < 2900000) { c.text = dates::show(excelDate(v, date1904)); return; }
    c.date = false;
    c.number = num::fromDouble(v);
    if (c.number) c.text = num::raw(*c.number);
}

static void putText(Cell& c, string s, bool date1904 = false) {
    (void)date1904;
    c.text = std::move(s);
    c.number = num::parse(c.text);
}

/// Whether a number format of Excel shows a day.
static bool dateFormat(int id, const string& code) {
    if ((id >= 14 && id <= 17) || id == 22 || (id >= 27 && id <= 36) || (id >= 50 && id <= 58)) return true;
    if (id < 164 && code.empty()) return false;
    bool quote = false, bracket = false;
    for (size_t i = 0; i < code.size(); i++) {
        char c = code[i];
        if (c == '"') quote = !quote;
        else if (quote) continue;
        else if (c == '\\' || c == '_' || c == '*') i++;
        else if (c == '[') bracket = true;
        else if (c == ']') bracket = false;
        else if (!bracket && (c == 'd' || c == 'D' || c == 'y' || c == 'Y')) return true;
    }
    return false;
}

/// "Dr" or "Cr" when the number format shows it behind the number, as the files saved by Tally do.
static string sideIn(const string& code) {
    for (const char* side : { "Dr", "Cr" }) if (code.find(side) != string::npos) {
        // Only when every part of the format agrees; otherwise it hangs on the sign.
        if (code.find(string(side) == "Dr" ? "Cr" : "Dr") == string::npos) return side;
    }
    return code.find("Dr") != string::npos ? code : "";
}

static void addSide(Cell& c, const string& side) {
    if (side.empty() || !c.number || *c.number == 0 || ends(lower(c.text), "r")) return;
    string s = side;
    if (s.size() > 2) { // "0.00 Cr;0.00 Dr": the first part is for positive numbers
        vector<string> parts = split(s, ';');
        const string& part = *c.number < 0 && parts.size() > 1 ? parts[1] : parts[0];
        s = part.find("Dr") != string::npos ? "Dr" : part.find("Cr") != string::npos ? "Cr" : "";
    }
    if (!s.empty()) c.text += " " + s;
}

// ---- .xlsx and .xlsm

static string richText(const Xml& n) {
    string s;
    for (auto& k : n.kids) {
        if (k->name == "t") s += k->text;
        else if (k->name == "r") for (auto& t : k->kids) if (t->name == "t") s += t->text;
    }
    return s;
}

static bool on(const string& s) { return s == "1" || s == "true"; }

Book readXlsx(const string& bytes) {
    Zip zip(bytes);
    if (!zip.contains("xl/workbook.xml")) {
        if (zip.contains("xl/workbook.bin")) throw Fail("Files of the type .xlsb cannot be read. Open it in Excel and save it as .xlsx.");
        throw Fail("This file has no worksheets that can be read.");
    }
    Book book;
    auto wb = Xml::parse(zip.read("xl/workbook.xml"));
    wb->each("workbookPr", [&](const Xml& p) { book.date1904 = on(p.attr("date1904")); });
    vector<string> shared;
    if (zip.contains("xl/sharedStrings.xml")) for (const Xml* si : Xml::parse(zip.read("xl/sharedStrings.xml"))->find("si")) shared.push_back(richText(*si));

    struct Style { bool date = false, locked = true, bold = false; int indent = 0; string side; };
    vector<Style> styles;
    if (zip.contains("xl/styles.xml")) {
        auto doc = Xml::parse(zip.read("xl/styles.xml"));
        std::map<string, string> formats;
        doc->each("numFmt", [&](const Xml& f) { formats[f.attr("numFmtId")] = f.attr("formatCode"); });
        vector<bool> bold;
        if (const Xml* fonts = doc->kid("fonts")) for (auto& f : fonts->kids) { const Xml* b = f->kid("b"); bold.push_back(b && b->attr("val") != "0" && b->attr("val") != "false"); }
        if (const Xml* xfs = doc->kid("cellXfs")) for (auto& xf : xfs->kids) {
            Style s;
            string id = xf->attr("numFmtId");
            s.date = dateFormat(atoi(id.c_str()), formats.count(id) ? formats[id] : "");
            if (formats.count(id)) s.side = sideIn(formats[id]);
            if (const Xml* p = xf->kid("protection")) s.locked = !(p->attr("locked") == "0" || p->attr("locked") == "false");
            if (const Xml* a = xf->kid("alignment")) s.indent = atoi(a->attr("indent").c_str());
            size_t font = (size_t)atoi(xf->attr("fontId").c_str());
            s.bold = font < bold.size() && bold[font];
            styles.push_back(s);
        }
    }
    std::map<string, string> targets;
    if (zip.contains("xl/_rels/workbook.xml.rels")) Xml::parse(zip.read("xl/_rels/workbook.xml.rels"))->each("Relationship", [&](const Xml& r) {
        string t = r.attr("Target");
        targets[r.attr("Id")] = starts(t, "/") ? t.substr(1) : "xl/" + t;
    });
    for (const Xml* s : wb->find("sheet")) {
        string part = targets[s->attr("id")];
        if (part.empty() || !zip.contains(part)) continue;
        auto doc = Xml::parse(zip.read(part));
        if (doc->name != "worksheet") continue;
        Sheet sheet;
        sheet.name = s->attr("name");
        sheet.part = part;
        sheet.hidden = !s->attr("state").empty() && s->attr("state") != "visible";
        doc->each("sheetProtection", [&](const Xml& p) { sheet.guarded = on(p.attr("sheet")); });
        doc->each("mergeCell", [&](const Xml& m) {
            auto ends = split(m.attr("ref"), ':');
            Sheet::Area a;
            if (ends.size() == 2 && parseRef(ends[0], a[0], a[1]) && parseRef(ends[1], a[2], a[3])) sheet.merges.push_back(a);
        });
        const Xml* data = doc->kid("sheetData");
        int row = 0;
        if (data) for (auto& r : data->kids) {
            row = r->attr("r").empty() ? row + 1 : atoi(r->attr("r").c_str());
            int col = 0;
            for (auto& c : r->kids) {
                if (c->name != "c") continue;
                int cr = row, cc = col + 1;
                if (!c->attr("r").empty() && !parseRef(c->attr("r"), cr, cc)) continue;
                col = cc;
                Cell cell;
                size_t style = (size_t)atoi(c->attr("s").c_str());
                if (style < styles.size()) { cell.date = styles[style].date; cell.locked = styles[style].locked; cell.bold = styles[style].bold; cell.indent = styles[style].indent; }
                cell.formula = c->kid("f") != nullptr;
                string type = c->attr("t");
                if (const Xml* is = c->kid("is")) putText(cell, richText(*is));
                if (const Xml* v = c->kid("v")) {
                    string t = v->text;
                    if (type == "s") { size_t i = (size_t)atoi(t.c_str()); putText(cell, i < shared.size() ? shared[i] : ""); }
                    else if (type == "str") putText(cell, t);
                    else if (type == "e") cell.text = t;
                    else if (type == "b") cell.text = t == "1" ? "Yes" : "No";
                    else if (type == "d") { cell.date = true; if (t.size() >= 10) cell.text = t.substr(8, 2) + "/" + t.substr(5, 2) + "/" + t.substr(0, 4); }
                    else { char* e = nullptr; double d = strtod(t.c_str(), &e); if (e != t.c_str()) { putNumber(cell, d, book.date1904); if (style < styles.size()) addSide(cell, styles[style].side); } }
                } else if (type.empty() && !c->kid("is")) cell.text.clear();
                sheet.cells[{ cr, cc }] = std::move(cell);
            }
        }
        book.sheets.push_back(std::move(sheet));
    }
    return book;
}

// ---- .xls: a small file system holding a stream of records

bool isOldOffice(string_view b) { return starts(b, "\xD0\xCF\x11\xE0\xA1\xB1\x1A\xE1"); }

static uint32_t le(string_view s, size_t at, int n) {
    uint32_t v = 0;
    for (int i = 0; i < n; i++) if (at + i < s.size()) v |= (uint32_t)(unsigned char)s[at + i] << (8 * i);
    return v;
}

namespace {
struct OldFile {
    string_view data;
    size_t sector = 512, mini = 64;
    vector<uint32_t> fat, miniFat;
    string miniData;
    struct Item { string name; uint32_t start = 0, size = 0; int type = 0; };
    vector<Item> items;

    string chain(uint32_t s, size_t size) const {
        string out;
        size_t guard = 0;
        while (s < 0xFFFFFFF0u && out.size() < size && guard++ <= fat.size()) {
            size_t at = (size_t)(s + 1) * sector;
            if (at >= data.size()) break;
            out += data.substr(at, sector);
            if (s >= fat.size()) break;
            s = fat[s];
        }
        if (out.size() > size) out.resize(size);
        return out;
    }

    explicit OldFile(string_view d) : data(d) {
        int shift = (int)le(d, 30, 2);
        if (shift != 9 && shift != 12) throw Fail("The file is damaged and cannot be read.");
        sector = (size_t)1 << shift;
        vector<uint32_t> parts;
        for (int i = 0; i < 109; i++) { uint32_t s = le(d, 76 + 4 * i, 4); if (s < 0xFFFFFFF0u) parts.push_back(s); }
        uint32_t more = le(d, 68, 4);
        for (size_t guard = 0; more < 0xFFFFFFF0u && guard < 4096; guard++) {
            size_t at = (size_t)(more + 1) * sector;
            if (at + sector > d.size()) break;
            for (size_t i = 0; i + 1 < sector / 4; i++) { uint32_t s = le(d, at + 4 * i, 4); if (s < 0xFFFFFFF0u) parts.push_back(s); }
            more = le(d, at + sector - 4, 4);
        }
        for (uint32_t s : parts) { size_t at = (size_t)(s + 1) * sector; if (at >= d.size()) continue; for (size_t i = 0; i < sector / 4; i++) fat.push_back(le(d, at + 4 * i, 4)); }
        string dir = chain(le(d, 48, 4), d.size());
        for (size_t at = 0; at + 128 <= dir.size(); at += 128) {
            Item it;
            size_t len = le(dir, at + 64, 2);
            if (len >= 2 && len <= 64) it.name = fromUtf16(dir.substr(at, len - 2), false);
            it.type = (unsigned char)dir[at + 66];
            it.start = le(dir, at + 116, 4);
            it.size = le(dir, at + 120, 4);
            items.push_back(it);
        }
        string mf = chain(le(d, 60, 4), d.size());
        for (size_t i = 0; i + 4 <= mf.size(); i += 4) miniFat.push_back(le(mf, i, 4));
        if (!items.empty()) miniData = chain(items[0].start, items[0].size);
    }

    bool read(const char* name, string& out) const {
        for (const Item& it : items) {
            if (it.type != 2 || lower(it.name) != lower(name)) continue;
            if (it.size >= le(data, 56, 4)) { out = chain(it.start, it.size); return true; }
            out.clear();
            uint32_t s = it.start;
            for (size_t guard = 0; s < 0xFFFFFFF0u && out.size() < it.size && guard <= miniFat.size(); guard++) {
                if ((size_t)s * mini >= miniData.size()) break;
                out += miniData.substr((size_t)s * mini, mini);
                if (s >= miniFat.size()) break;
                s = miniFat[s];
            }
            if (out.size() > it.size) out.resize(it.size);
            return true;
        }
        return false;
    }
};

/// Reads a record that can go on in the records after it.
struct Pieces {
    vector<string_view> parts;
    size_t part = 0, at = 0;
    bool done() { while (part < parts.size() && at >= parts[part].size()) { part++; at = 0; } return part >= parts.size(); }
    uint32_t get(int n) { uint32_t v = 0; for (int i = 0; i < n; i++) { if (done()) return v; v |= (uint32_t)(unsigned char)parts[part][at++] << (8 * i); } return v; }
    void skip(size_t n) { while (n > 0 && !done()) { size_t k = std::min(n, parts[part].size() - at); at += k; n -= k; } }
    /// Text whose letters can change between one and two bytes at the start of the next record.
    string text(size_t letters, bool wide) {
        std::u16string s;
        while (letters > 0) {
            if (part >= parts.size()) break;
            if (at >= parts[part].size()) { part++; at = 0; if (part >= parts.size() || parts[part].empty()) break; wide = parts[part][at++] & 1; continue; }
            if (wide) { uint32_t v = (unsigned char)parts[part][at++]; if (at < parts[part].size()) v |= (uint32_t)(unsigned char)parts[part][at++] << 8; s += (char16_t)v; }
            else s += (char16_t)(unsigned char)parts[part][at++];
            letters--;
        }
        return fromUtf16(s);
    }
};
}

static double rk(uint32_t v) {
    double d;
    if (v & 2) d = (double)((int32_t)v >> 2);
    else { uint64_t bits = (uint64_t)(v & 0xFFFFFFFCu) << 32; memcpy(&d, &bits, 8); }
    return v & 1 ? d / 100 : d;
}

static double real8(string_view s, size_t at) {
    uint64_t v = (uint64_t)le(s, at, 4) | (uint64_t)le(s, at + 4, 4) << 32;
    double d;
    memcpy(&d, &v, 8);
    return d;
}

Book readXls(const string& bytes) {
    OldFile file(bytes);
    string s;
    bool five = false;
    if (!file.read("Workbook", s)) {
        string x;
        if (file.read("EncryptedPackage", x)) throw Fail("This file needs a password to open. Save a copy without the password and import that.");
        if (file.read("WordDocument", x)) throw Fail("Old Word files (.doc) cannot be read. Open it in Word and save it as .docx or PDF.");
        if (!file.read("Book", s)) throw Fail("This file has no worksheets that can be read.");
        five = true;
    }
    Book book;
    vector<string> shared;
    std::map<int, string> formats;
    struct Style { int format = 0; bool locked = true, bold = false; int indent = 0; };
    vector<Style> styles;
    vector<bool> bold;
    struct Place { size_t at; string name; bool hidden; };
    vector<Place> places;

    auto record = [&](size_t& at, int& type, string_view& body) {
        if (at + 4 > s.size()) return false;
        type = (int)le(s, at, 2);
        size_t n = le(s, at + 2, 2);
        if (at + 4 + n > s.size()) return false;
        body = string_view(s).substr(at + 4, n);
        at += 4 + n;
        return true;
    };
    auto bytesText = [&](string_view b) { string r; for (char c : b) appendUtf8(r, cp1252((unsigned char)c)); return r; };
    // Text with a length of one or two bytes in front
    auto shortText = [&](string_view b, size_t at, int lengthBytes) {
        size_t n = le(b, at, lengthBytes);
        at += lengthBytes;
        if (five) return bytesText(at < b.size() ? b.substr(at, n) : string_view());
        Pieces p;
        p.parts = { b };
        p.at = at;
        int flags = (int)p.get(1);
        if (flags & 8) p.skip(2);
        if (flags & 4) p.skip(4);
        return p.text(n, flags & 1);
    };

    size_t at = 0;
    int type;
    string_view body;
    while (record(at, type, body)) {
        if (type == 0x0A) break;
        if (type == 0x2F) throw Fail("This file needs a password to open. Save a copy without the password and import that.");
        if (type == 0x22) book.date1904 = le(body, 0, 2) == 1;
        else if (type == 0x31) bold.push_back(le(body, 6, 2) >= 600);
        else if (type == 0x41E) formats[(int)le(body, 0, 2)] = shortText(body, 2, five ? 1 : 2);
        else if (type == 0xE0) {
            Style st;
            size_t font = le(body, 0, 2);
            if (font > 4) font--; // there is no font number 4
            st.bold = font < bold.size() && bold[font];
            st.format = (int)le(body, 2, 2);
            st.locked = le(body, 4, 2) & 1;
            if (!five) st.indent = (int)(le(body, 8, 1) & 15);
            styles.push_back(st);
        }
        else if (type == 0x85) { if ((le(body, 5, 1) & 15) == 0) places.push_back({ le(body, 0, 4), shortText(body, 6, 1), (le(body, 4, 1) & 3) != 0 }); }
        else if (type == 0xFC) {
            Pieces p;
            p.parts.push_back(body);
            for (;;) { size_t next = at; int t; string_view b; if (!record(next, t, b) || t != 0x3C) break; p.parts.push_back(b); at = next; }
            p.skip(4);
            uint32_t count = p.get(4);
            for (uint32_t i = 0; i < count && !p.done(); i++) {
                size_t n = p.get(2);
                int flags = (int)p.get(1);
                size_t runs = flags & 8 ? p.get(2) : 0, extra = flags & 4 ? p.get(4) : 0;
                shared.push_back(p.text(n, flags & 1));
                p.skip(runs * 4 + extra);
            }
        }
    }
    for (const Place& place : places) {
        Sheet sheet;
        sheet.name = place.name;
        sheet.hidden = place.hidden;
        at = place.at;
        int depth = 0;
        std::pair<int, int> pending{ 0, 0 };
        std::map<std::pair<int, int>, string> sides;
        auto cell = [&](size_t row, size_t col, size_t xf) -> Cell& {
            Cell& c = sheet.cells[{ (int)row + 1, (int)col + 1 }];
            if (xf < styles.size()) { const Style& st = styles[xf]; if (formats.count(st.format)) if (string side = sideIn(formats[st.format]); !side.empty()) sides[{ (int)row + 1, (int)col + 1 }] = side; c.date = dateFormat(st.format, formats.count(st.format) ? formats[st.format] : ""); c.locked = st.locked; c.bold = st.bold; c.indent = st.indent; }
            return c;
        };
        while (record(at, type, body)) {
            if (type == 0x809) { depth++; continue; }
            if (type == 0x0A) { if (--depth <= 0) break; continue; }
            if (depth > 1) continue; // a chart inside the sheet
            size_t row = le(body, 0, 2), col = le(body, 2, 2), xf = le(body, 4, 2);
            switch (type) {
            case 0x12: sheet.guarded = le(body, 0, 2) != 0; break;
            case 0x203: if (body.size() >= 14) putNumber(cell(row, col, xf), real8(body, 6), book.date1904); break;
            case 0x27E: putNumber(cell(row, col, xf), rk(le(body, 6, 4)), book.date1904); break;
            case 0xBD: for (size_t i = 4; i + 6 <= body.size() - 2; i += 6, col++) putNumber(cell(row, col, le(body, i, 2)), rk(le(body, i + 2, 4)), book.date1904); break;
            case 0xFD: { size_t i = le(body, 6, 4); putText(cell(row, col, xf), i < shared.size() ? shared[i] : ""); break; }
            case 0x204: case 0xD6: putText(cell(row, col, xf), shortText(body, 6, 2)); break;
            case 0x205: { Cell& c = cell(row, col, xf); if (le(body, 7, 1) == 0) c.text = le(body, 6, 1) ? "Yes" : "No"; break; }
            case 0x201: cell(row, col, xf); break;
            case 0xBE: for (size_t i = 4; i + 2 <= body.size() - 2; i += 2, col++) cell(row, col, le(body, i, 2)); break;
            case 0x06: {
                Cell& c = cell(row, col, xf);
                c.formula = true;
                pending = { (int)row + 1, (int)col + 1 };
                if (le(body, 12, 2) != 0xFFFF) { if (body.size() >= 14) putNumber(c, real8(body, 6), book.date1904); }
                else if (le(body, 6, 1) == 1) c.text = le(body, 8, 1) ? "Yes" : "No";
                break;
            }
            case 0x207: if (pending.first) putText(sheet.cells[pending], shortText(body, 0, 2)); break;
            case 0xE5: { size_t n = le(body, 0, 2); for (size_t i = 0; i < n && 2 + i * 8 + 8 <= body.size(); i++) sheet.merges.push_back({ (int)le(body, 2 + i * 8, 2) + 1, (int)le(body, 6 + i * 8, 2) + 1, (int)le(body, 4 + i * 8, 2) + 1, (int)le(body, 8 + i * 8, 2) + 1 }); break; }
            default: break;
            }
        }
        for (auto& side : sides) addSide(sheet.cells[side.first], side.second);
        book.sheets.push_back(std::move(sheet));
    }
    return book;
}

// ---- .ods

static string odText(const Xml& n) {
    string s;
    bool first = true;
    for (auto& k : n.kids) if (k->name == "p") { if (!first) s += ' '; s += k->all(); first = false; }
    return s;
}

Book readOds(const string& bytes) {
    Zip zip(bytes);
    auto doc = Xml::parse(zip.read("content.xml"));
    Book book;
    for (const Xml* t : doc->find("table")) {
        Sheet sheet;
        sheet.name = t->attr("name");
        int row = 0;
        std::function<void(const Xml&)> rows = [&](const Xml& parent) {
            for (auto& r : parent.kids) {
                if (r->name == "table-header-rows" || r->name == "table-row-group" || r->name == "table-rows") { rows(*r); continue; }
                if (r->name != "table-row") continue;
                int again = std::max(1, atoi(r->attr("number-rows-repeated").c_str())), col = 0;
                bool any = false;
                vector<std::pair<int, Cell>> found;
                for (auto& c : r->kids) {
                    if (c->name != "table-cell" && c->name != "covered-table-cell") continue;
                    int times = std::max(1, atoi(c->attr("number-columns-repeated").c_str()));
                    Cell cell;
                    string type = c->attr("value-type"), text = odText(*c);
                    cell.formula = !c->attr("formula").empty();
                    if (type == "float" || type == "currency" || type == "percentage") putNumber(cell, atof(c->attr("value").c_str()), false);
                    else if (type == "date" && c->attr("date-value").size() >= 10) { string v = c->attr("date-value"); cell.date = true; cell.text = v.substr(8, 2) + "/" + v.substr(5, 2) + "/" + v.substr(0, 4); }
                    else putText(cell, text);
                    int spanC = atoi(c->attr("number-columns-spanned").c_str()), spanR = atoi(c->attr("number-rows-spanned").c_str());
                    if (spanC > 1 || spanR > 1) sheet.merges.push_back({ row + 1, col + 1, row + std::max(1, spanR), col + std::max(1, spanC) });
                    if (!cell.text.empty()) { any = true; for (int k = 0; k < std::min(times, 256); k++) found.emplace_back(col + k + 1, cell); }
                    col += times;
                }
                if (any) for (int k = 0; k < std::min(again, 1000); k++) for (auto& f : found) sheet.cells[{ row + k + 1, f.first }] = f.second;
                row += again;
            }
        };
        rows(*t);
        book.sheets.push_back(std::move(sheet));
    }
    return book;
}

// ---- .csv and other plain text

Book readCsv(const string& text, const string& name) {
    Book book;
    Sheet sheet;
    sheet.name = name;
    // The sign that stands most often outside quotes parts the columns.
    std::map<char, int> seen;
    bool quote = false;
    for (size_t i = 0; i < text.size() && i < 20000; i++) { if (text[i] == '"') quote = !quote; else if (!quote && (text[i] == ',' || text[i] == ';' || text[i] == '\t' || text[i] == '|')) seen[text[i]]++; }
    char part = ',';
    for (char c : { ',', ';', '|', '\t' }) if (seen[c] > 0 && (seen[c] > seen[part] || c == '\t')) part = c;
    int row = 1, col = 1;
    string field;
    auto put = [&]() { string t = trim(field); if (!t.empty()) { Cell c; putText(c, t); c.indent = (int)(field.size() - trim(field + "x").size() + 1); sheet.cells[{ row, col }] = c; } field.clear(); };
    for (size_t i = 0; i < text.size(); i++) {
        char c = text[i];
        if (c == '"' && trim(field).empty()) {
            field.clear();
            for (i++; i < text.size(); i++) { if (text[i] != '"') field += text[i]; else if (i + 1 < text.size() && text[i + 1] == '"') { field += '"'; i++; } else break; }
        }
        else if (c == part) { put(); col++; }
        else if (c == '\n') { put(); row++; col = 1; }
        else if (c != '\r') field += c;
    }
    put();
    book.sheets.push_back(std::move(sheet));
    return book;
}

// ---- HTML

Book readHtml(const string& text) {
    auto doc = Xml::parseHtml(text);
    Book book;
    Sheet sheet;
    sheet.name = "Page";
    int row = 0;
    string loose;
    auto flush = [&]() { string t = squeeze(loose); if (!t.empty()) { Cell c; putText(c, t); sheet.cells[{ ++row, 1 }] = c; } loose.clear(); };
    static const std::set<string> blocks = { "p", "div", "h1", "h2", "h3", "h4", "li", "br", "tr", "center" };
    std::function<void(const Xml&)> walk = [&](const Xml& n) {
        if (n.name == "table") {
            flush();
            std::map<std::pair<int, int>, bool> taken;
            std::function<void(const Xml&)> rows = [&](const Xml& p) {
                for (auto& k : p.kids) {
                    if (k->name != "tr") { if (k->name != "table" && k->name != "td") rows(*k); continue; }
                    row++;
                    int col = 1;
                    for (auto& c : k->kids) {
                        if (c->name != "td" && c->name != "th") continue;
                        while (taken.count({ row, col })) col++;
                        int spanC = std::min(200, std::max(1, atoi(c->attr("colspan").c_str()))), spanR = std::min(500, std::max(1, atoi(c->attr("rowspan").c_str())));
                        if (!c->find("table").empty()) { int keep = row; walk(*c); if (row == keep) row++; }
                        else {
                            string raw = c->all(), t = squeeze(raw);
                            if (!t.empty()) {
                                Cell cell;
                                putText(cell, t);
                                size_t lead = 0;
                                while (raw.compare(lead, 2, "\xC2\xA0") == 0) lead += 2;
                                cell.indent = (int)lead / 2;
                                cell.bold = c->name == "th" || !c->find("b").empty() || !c->find("strong").empty();
                                sheet.cells[{ row, col }] = cell;
                            }
                        }
                        if (spanC > 1 || spanR > 1) sheet.merges.push_back({ row, col, row + spanR - 1, col + spanC - 1 });
                        for (int a = 0; a < spanR; a++) for (int b = 0; b < spanC; b++) taken[{ row + a, col + b }] = true;
                        col += spanC;
                    }
                }
            };
            rows(n);
            row++;
            return;
        }
        if (n.name == "script" || n.name == "style" || n.name == "title") return;
        if (blocks.count(n.name)) flush();
        if (n.name == "#") loose += n.text;
        for (auto& k : n.kids) walk(*k);
        if (blocks.count(n.name)) flush();
    };
    walk(*doc);
    flush();
    book.sheets.push_back(std::move(sheet));
    return book;
}

// ---- XML Spreadsheet 2003

Book readXmlSheet(const string& text) {
    auto doc = Xml::parse(text);
    Book book;
    for (const Xml* w : doc->find("Worksheet")) {
        Sheet sheet;
        sheet.name = w->attr("Name");
        const Xml* table = w->kid("Table");
        int row = 0;
        if (table) for (auto& r : table->kids) {
            if (r->name != "Row") continue;
            row = r->attr("Index").empty() ? row + 1 : atoi(r->attr("Index").c_str());
            int col = 0;
            for (auto& c : r->kids) {
                if (c->name != "Cell") continue;
                col = c->attr("Index").empty() ? col + 1 : atoi(c->attr("Index").c_str());
                Cell cell;
                cell.formula = !c->attr("Formula").empty();
                if (const Xml* d = c->kid("Data")) {
                    string type = d->attr("Type"), v = d->all();
                    if (type == "Number") putNumber(cell, atof(v.c_str()), false);
                    else if (type == "DateTime" && v.size() >= 10) { cell.date = true; cell.text = v.substr(8, 2) + "/" + v.substr(5, 2) + "/" + v.substr(0, 4); }
                    else putText(cell, v);
                }
                if (!cell.text.empty()) sheet.cells[{ row, col }] = cell;
                int across = atoi(c->attr("MergeAcross").c_str()), down = atoi(c->attr("MergeDown").c_str());
                if (across > 0 || down > 0) sheet.merges.push_back({ row, col, row + down, col + across });
                col += across;
            }
        }
        book.sheets.push_back(std::move(sheet));
    }
    if (book.sheets.empty()) throw Fail("This XML file is not from Tally or Excel, so it cannot be read.");
    return book;
}

// ---- .docx

Book readDocx(const string& bytes) {
    Zip zip(bytes);
    auto doc = Xml::parse(zip.read("word/document.xml"));
    Book book;
    Sheet sheet;
    sheet.name = "Document";
    int row = 0;
    std::function<string(const Xml&)> textOf = [&](const Xml& n) {
        string s;
        for (auto& k : n.kids) {
            if (k->name == "t") s += k->text;
            else if (k->name == "tab") s += '\t';
            else if (k->name == "br" || k->name == "cr") s += ' ';
            else if (k->name == "p") { if (!s.empty()) s += ' '; s += textOf(*k); }
            else if (k->name != "tbl" && k->name != "delText" && k->name != "instrText") s += textOf(*k);
        }
        return s;
    };
    std::function<void(const Xml&)> walk = [&](const Xml& n) {
        for (auto& k : n.kids) {
            if (k->name == "p") {
                string t = textOf(*k);
                if (trim(t).empty()) continue;
                row++;
                int col = 1;
                for (const string& part : split(t, '\t')) { string v = squeeze(part); if (!v.empty()) { Cell c; putText(c, v); sheet.cells[{ row, col }] = c; } col++; }
            } else if (k->name == "tbl") {
                for (auto& r : k->kids) {
                    if (r->name != "tr") continue;
                    row++;
                    int col = 1, below = row;
                    for (auto& c : r->kids) {
                        const Xml* tc = c->name == "tc" ? c.get() : c->name == "sdt" && c->kid("sdtContent") ? c->kid("sdtContent")->kid("tc") : nullptr;
                        if (!tc) continue;
                        int span = 1;
                        if (const Xml* pr = tc->kid("tcPr")) if (const Xml* g = pr->kid("gridSpan")) span = std::max(1, atoi(g->attr("val").c_str()));
                        string t = squeeze(textOf(*tc));
                        if (!t.empty()) { Cell cell; putText(cell, t); sheet.cells[{ row, col }] = cell; }
                        if (span > 1) sheet.merges.push_back({ row, col, row, col + span - 1 });
                        col += span;
                        if (tc->kid("tbl")) { int keep = row; row = below; walk(*tc); below = row; row = keep; }
                    }
                    row = below;
                }
            } else if (k->name == "sdt" || k->name == "sdtContent" || k->name == "body") walk(*k);
        }
    };
    walk(*doc);
    book.sheets.push_back(std::move(sheet));
    return book;
}

Book Book::read(const string& bytes, const string& name) {
    if (bytes.empty()) throw Fail("The file is empty.");
    if (Zip::looksLike(bytes)) {
        Zip zip(bytes);
        if (zip.contains("word/document.xml")) return readDocx(bytes);
        if (zip.contains("content.xml")) return readOds(bytes);
        return readXlsx(bytes);
    }
    if (isOldOffice(bytes)) return readXls(bytes);
    string text = decodeText(bytes), head = lower(text.substr(0, 4000));
    if (has(head, "urn:schemas-microsoft-com:office:spreadsheet") && has(head, "<?xml")) return readXmlSheet(text);
    if (has(head, "<html") || has(head, "<table") || has(head, "<!doctype html") || has(head, "<body")) return readHtml(text);
    size_t odd = 0;
    for (size_t i = 0; i < bytes.size() && i < 4000; i++) odd += (unsigned char)bytes[i] < 9;
    if (odd > 2 && !starts(bytes, "\xFF\xFE") && !starts(bytes, "\xFE\xFF")) throw Fail("This type of file cannot be read. Use Excel, PDF, Word, CSV, HTML, XML or JSON.");
    return readCsv(text, name);
}

} // namespace aoc
