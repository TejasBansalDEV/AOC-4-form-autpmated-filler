#include "pdf.h"

#include "../core/zip.h"
#include "crypt.h"
#include "glyphs.h"

#include <algorithm>
#include <cmath>
#include <cstring>

namespace aoc {

typedef unsigned char u8;

static bool delimiter(char c) { return strchr("()<>[]{}/%", c) != nullptr && c; }
static bool blank(char c) { return isSpace(c) || c == '\0'; }

/// Reads the PDF language, in files and in page contents alike.
struct PdfLexer {
    string_view s;
    size_t at;
    explicit PdfLexer(string_view text, size_t from = 0) : s(text), at(from) {}

    void skip() {
        while (at < s.size()) {
            if (blank(s[at])) at++;
            else if (s[at] == '%') { while (at < s.size() && s[at] != '\n' && s[at] != '\r') at++; }
            else break;
        }
    }
    bool end() { skip(); return at >= s.size(); }

    static int hex(char c) { return isDigit(c) ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1; }

    string literal() {
        string r;
        int depth = 1;
        at++;
        while (at < s.size()) {
            char c = s[at++];
            if (c == '(') depth++;
            else if (c == ')') { if (--depth == 0) break; }
            else if (c == '\\' && at < s.size()) {
                c = s[at++];
                if (c == 'n') r += '\n'; else if (c == 'r') r += '\r'; else if (c == 't') r += '\t'; else if (c == 'b') r += '\b'; else if (c == 'f') r += '\f';
                else if (c >= '0' && c <= '7') {
                    int v = c - '0';
                    for (int i = 0; i < 2 && at < s.size() && s[at] >= '0' && s[at] <= '7'; i++) v = v * 8 + (s[at++] - '0');
                    r += (char)v;
                }
                else if (c == '\r') { if (at < s.size() && s[at] == '\n') at++; }
                else if (c != '\n') r += c;
                continue;
            }
            r += c;
        }
        return r;
    }

    string hexText() {
        string r;
        int half = -1;
        at++;
        while (at < s.size() && s[at] != '>') {
            int h = hex(s[at++]);
            if (h < 0) continue;
            if (half < 0) half = h; else { r += (char)(half * 16 + h); half = -1; }
        }
        if (at < s.size()) at++;
        if (half >= 0) r += (char)(half * 16);
        return r;
    }

    string word() {
        size_t from = at;
        while (at < s.size() && !blank(s[at]) && !delimiter(s[at])) at++;
        return string(s.substr(from, at - from));
    }

    string name() {
        at++;
        string raw = word(), r;
        for (size_t i = 0; i < raw.size(); i++) {
            if (raw[i] == '#' && i + 2 < raw.size() && hex(raw[i + 1]) >= 0 && hex(raw[i + 2]) >= 0) { r += (char)(hex(raw[i + 1]) * 16 + hex(raw[i + 2])); i += 2; }
            else r += raw[i];
        }
        return r;
    }

    /// An object, or an operator in op when this is page content.
    PdfObj object(string* op = nullptr, int depth = 0) {
        PdfObj o;
        skip();
        if (at >= s.size() || depth > 60) { at = std::max(at, depth > 60 ? s.size() : at); return o; }
        char c = s[at];
        if (c == '(') { o.kind = PdfObj::Text; o.text = literal(); }
        else if (c == '/') { o.kind = PdfObj::Name; o.text = name(); }
        else if (c == '<' && at + 1 < s.size() && s[at + 1] == '<') {
            at += 2;
            o.kind = PdfObj::Dict;
            o.dict = std::make_shared<PdfDict>();
            for (;;) {
                skip();
                if (at >= s.size()) break;
                if (s[at] == '>') { at += at + 1 < s.size() && s[at + 1] == '>' ? 2 : 1; break; }
                if (s[at] != '/') { size_t was = at; object(op, depth + 1); if (at == was) at++; continue; }
                string key = name();
                skip();
                if (at < s.size() && s[at] == '>') break;
                (*o.dict)[key] = object(op, depth + 1);
            }
        }
        else if (c == '<') { o.kind = PdfObj::Text; o.text = hexText(); }
        else if (c == '[') {
            at++;
            o.kind = PdfObj::List;
            o.list = std::make_shared<vector<PdfObj>>();
            for (;;) {
                skip();
                if (at >= s.size()) break;
                if (s[at] == ']') { at++; break; }
                size_t was = at;
                PdfObj x = object(op, depth + 1);
                if (at == was) { at++; continue; }
                o.list->push_back(std::move(x));
            }
        }
        else if (isDigit(c) || c == '+' || c == '-' || c == '.') {
            o.kind = PdfObj::Number;
            size_t from = at;
            bool minus = false, whole = true;
            while (at < s.size() && (s[at] == '+' || s[at] == '-')) { if (s[at] == '-') minus = true; at++; }
            double v = 0, unit = 0.1;
            bool point = false;
            while (at < s.size() && (isDigit(s[at]) || s[at] == '.' || s[at] == '-')) {
                if (s[at] == '.') { point = true; whole = false; }
                else if (s[at] == '-') { at++; while (at < s.size() && (isDigit(s[at]) || s[at] == '.')) at++; break; } // some writers print 0.00-35
                else if (point) { v += (s[at] - '0') * unit; unit /= 10; }
                else v = v * 10 + (s[at] - '0');
                at++;
            }
            if (at == from) at++;
            o.number = minus ? -v : v;
            if (!op && whole && !minus && v < 1e7) { // "12 0 R"
                size_t back = at;
                skip();
                size_t g = at;
                while (at < s.size() && isDigit(s[at])) at++;
                if (at > g && at - g < 6) {
                    int gen = atoi(string(s.substr(g, at - g)).c_str());
                    skip();
                    if (at < s.size() && s[at] == 'R' && (at + 1 >= s.size() || blank(s[at + 1]) || delimiter(s[at + 1]))) { at++; o.kind = PdfObj::Ref; o.gen = gen; return o; }
                }
                at = back;
            }
        }
        else if (delimiter(c)) at++;
        else {
            string w = word();
            if (w.empty()) { at++; return o; }
            if (w == "true" || w == "false") { o.kind = PdfObj::Bool; o.number = w == "true"; }
            else if (w != "null" && op && depth == 0) *op = w;
        }
        return o;
    }
};

static int whole(const PdfObj& o, int otherwise = 0) { return o.kind == PdfObj::Number && std::fabs(o.number) < 2e9 ? (int)o.number : otherwise; }

// Opening the file

PdfFile::PdfFile(string bytes) : data(std::move(bytes)) {
    if (!looksLike(data)) throw Fail("This is not a PDF file, or it is damaged.");
    bool ok = false;
    try { ok = readTables(); if (ok) { unlock(); std::set<int> seen; walk(at(at(trailer, "Root"), "Pages"), seen, 0); } } catch (const Fail&) { if (cryptVersion < 0) throw; pages.clear(); }
    if (pages.empty()) {
        cache.clear(); packs.clear(); busy.clear();
        rebuild();
        unlock();
        std::set<int> seen;
        walk(at(at(trailer, "Root"), "Pages"), seen, 0);
        if (pages.empty()) for (auto& t : table) { PdfObj o = object(t.first); if (o.dict && at(o, "Type").isName("Page")) pages.push_back(t.first); }
    }
    if (pages.empty()) throw Fail("This PDF has no pages that can be read. It may be damaged.");
}

bool PdfFile::readTables() {
    size_t e = data.rfind("startxref");
    if (e == string::npos) return false;
    PdfLexer lex(data, e + 9);
    startXref = (size_t)whole(lex.object());
    size_t header = data.find("%PDF-"); // junk before the header moves every address
    std::set<size_t> seen;
    vector<size_t> todo = { startXref };
    while (!todo.empty()) {
        size_t next = todo.back();
        todo.pop_back();
        if (!seen.insert(next).second) continue;
        PdfObj before = trailer;
        trailer = PdfObj();
        if (!readTable(next) && !(header && readTable(next + header))) return false;
        PdfObj mine = trailer;
        if (mine.dict) {
            auto old = mine.dict->find("Prev"), hybrid = mine.dict->find("XRefStm");
            if (old != mine.dict->end()) todo.push_back((size_t)whole(old->second));
            if (hybrid != mine.dict->end()) todo.push_back((size_t)whole(hybrid->second));
        }
        if (before.dict) { if (mine.dict) for (auto& x : *mine.dict) before.dict->insert(x); trailer = before; }
    }
    return trailer.dict && trailer.dict->count("Root");
}

bool PdfFile::readTable(size_t from) {
    if (from >= data.size()) return false;
    PdfLexer lex(data, from);
    lex.skip();
    if (data.compare(lex.at, 4, "xref") == 0) {
        lex.at += 4;
        for (;;) {
            lex.skip();
            if (data.compare(lex.at, 7, "trailer") == 0) { lex.at += 7; break; }
            string op;
            PdfObj a = lex.object(&op), b = lex.object(&op);
            if (a.kind != PdfObj::Number || b.kind != PdfObj::Number || b.number > 5e6) return false;
            for (int i = 0; i < whole(b); i++) {
                PdfObj where = lex.object(&op), gen = lex.object(&op);
                op.clear();
                lex.object(&op);
                if (op != "n" && op != "f") return false;
                int n = whole(a) + i;
                size = std::max(size, n + 1);
                if (op == "n" && !table.count(n)) table[n] = { 'n', (size_t)where.number, 0, whole(gen) };
                else if (op == "f" && !table.count(n)) table[n] = { 0, 0, 0, 0 };
                op.clear();
            }
        }
        trailer = lex.object();
        if (trailer.dict && trailer.dict->count("Size")) size = std::max(size, whole((*trailer.dict)["Size"]));
        return trailer.dict != nullptr;
    }
    // A cross-reference stream
    string op;
    PdfObj n = lex.object(&op), g = lex.object(&op);
    lex.object(&op);
    if (n.kind != PdfObj::Number || op != "obj") return false;
    PdfObj o = lex.object();
    if (!o.dict) return false;
    lex.skip();
    if (data.compare(lex.at, 6, "stream") != 0) return false;
    size_t body = lex.at + 6;
    if (body < data.size() && data[body] == '\r') body++;
    if (body < data.size() && data[body] == '\n') body++;
    o.stream = true;
    o.from = body;
    auto len = o.dict->find("Length");
    o.length = len != o.dict->end() && len->second.kind == PdfObj::Number ? (size_t)len->second.number : 0;
    if (!o.length || o.from + o.length > data.size()) { size_t e = data.find("endstream", body); if (e == string::npos) return false; o.length = e - body; }
    string rows = filter(data.substr(o.from, o.length), o);
    auto w = o.dict->find("W");
    if (w == o.dict->end() || !w->second.list || w->second.list->size() < 3) return false;
    int width[3];
    for (int i = 0; i < 3; i++) { width[i] = whole((*w->second.list)[i]); if (width[i] < 0 || width[i] > 8) return false; }
    size_t line = width[0] + width[1] + width[2];
    if (!line) return false;
    int total = whole((*o.dict)["Size"]);
    size = std::max(size, total);
    vector<PdfObj> index;
    if (o.dict->count("Index") && (*o.dict)["Index"].list) index = *(*o.dict)["Index"].list;
    else { PdfObj zero, all; zero.kind = all.kind = PdfObj::Number; all.number = total; index = { zero, all }; }
    size_t p = 0;
    for (size_t i = 0; i + 1 < index.size(); i += 2)
        for (int k = 0; k < whole(index[i + 1]) && p + line <= rows.size(); k++) {
            uint64_t v[3] = { 1, 0, 0 };
            for (int j = 0; j < 3; j++) { if (width[j]) v[j] = 0; for (int b = 0; b < width[j]; b++) v[j] = v[j] << 8 | (u8)rows[p++]; }
            int num = whole(index[i]) + k;
            if (table.count(num)) continue;
            if (v[0] == 1) table[num] = { 'n', (size_t)v[1], 0, (int)v[2] };
            else if (v[0] == 2) table[num] = { 'c', (size_t)v[1], (int)v[2], 0 };
            else table[num] = { 0, 0, 0, 0 };
        }
    trailer = o;
    trailer.stream = false;
    return true;
}

/// For damaged files: finds every "12 0 obj" by looking at the whole file.
void PdfFile::rebuild() {
    table.clear();
    pages.clear();
    trailer = PdfObj();
    trailer.kind = PdfObj::Dict;
    trailer.dict = std::make_shared<PdfDict>();
    for (size_t p = data.find("obj"); p != string::npos; p = data.find("obj", p + 3)) {
        if (p >= 3 && data.compare(p - 3, 3, "end") == 0) continue;
        size_t i = p;
        auto back = [&](bool digits) { size_t e = i; while (i > 0 && (digits ? isDigit(data[i - 1]) : blank(data[i - 1]))) i--; return e - i; };
        back(false);
        if (!back(true)) continue;
        int gen = atoi(data.c_str() + i);
        if (!back(false)) continue;
        size_t digits = back(true);
        if (!digits || digits > 8) continue;
        int n = atoi(data.c_str() + i);
        table[n] = { 'n', i, 0, gen };
        size = std::max(size, n + 1);
    }
    for (size_t p = data.find("trailer"); p != string::npos; p = data.find("trailer", p + 7)) {
        PdfLexer lex(data, p + 7);
        PdfObj t = lex.object();
        if (t.dict) for (auto& x : *t.dict) (*trailer.dict)[x.first] = x.second;
    }
    vector<int> list;
    for (auto& t : table) list.push_back(t.first);
    vector<int> streams;
    for (int n : list) {
        PdfObj o = object(n);
        if (!o.dict) continue;
        auto type = o.dict->find("Type");
        if (type == o.dict->end()) continue;
        if (type->second.isName("ObjStm")) streams.push_back(n);
        if (type->second.isName("XRef")) for (const char* k : { "Root", "Encrypt", "ID" }) if (o.dict->count(k)) (*trailer.dict)[k] = (*o.dict)[k];
        if (type->second.isName("Catalog") && !trailer.dict->count("Root")) { PdfObj r; r.kind = PdfObj::Ref; r.number = n; (*trailer.dict)["Root"] = r; }
    }
    if (!streams.empty()) {
        cache.clear();
        unlock();
        for (int n : streams) {
            PdfObj o = object(n);
            string body;
            try { body = streamData(o); } catch (const Fail&) { continue; }
            PdfLexer lex(body);
            for (int i = 0; i < whole(at(o, "N")); i++) { string op; int num = whole(lex.object(&op)); lex.object(&op); if (num > 0 && !table.count(num)) { table[num] = { 'c', (size_t)n, i, 0 }; size = std::max(size, num + 1); } }
        }
        if (!trailer.dict->count("Root")) for (auto& t : std::map<int, Place>(table)) if (t.second.kind == 'c') { PdfObj o = object(t.first); if (o.dict && at(o, "Type").isName("Catalog")) { PdfObj r; r.kind = PdfObj::Ref; r.number = t.first; (*trailer.dict)["Root"] = r; } }
    }
}

void PdfFile::walk(const PdfObj& node, std::set<int>& seen, int depth) {
    if (!node.dict || depth > 60 || pages.size() > 5000) return;
    PdfObj kids = at(node, "Kids");
    if (!kids.list) return;
    for (const PdfObj& k : *kids.list) {
        if (k.kind != PdfObj::Ref || !seen.insert((int)k.number).second) continue;
        PdfObj o = resolve(k);
        if (!o.dict) continue;
        if (at(o, "Kids").list) walk(o, seen, depth + 1);
        else pages.push_back((int)k.number);
    }
}

PdfObj PdfFile::object(int n) {
    auto hit = cache.find(n);
    if (hit != cache.end()) return hit->second;
    auto place = table.find(n);
    if (place == table.end() || !place->second.kind || !busy.insert(n).second) return PdfObj();
    struct Done { std::set<int>& b; int n; ~Done() { b.erase(n); } } done{ busy, n };
    PdfObj o;
    Place where = place->second;
    if (where.kind == 'c') {
        int pack = (int)where.at;
        if (!packs.count(pack)) {
            vector<std::pair<int, PdfObj>> list;
            PdfObj s = object(pack);
            if (s.stream) {
                string body = streamData(s);
                PdfLexer lex(body);
                size_t first = (size_t)whole(at(s, "First"));
                vector<std::pair<int, size_t>> index;
                string op;
                for (int i = 0; i < whole(at(s, "N")) && !lex.end(); i++) { int num = whole(lex.object(&op)); size_t off = (size_t)whole(lex.object(&op)); index.emplace_back(num, first + off); }
                for (auto& x : index) { PdfLexer one(body, std::min(x.second, body.size())); list.emplace_back(x.first, one.object()); }
            }
            packs[pack] = std::move(list);
        }
        auto& list = packs[pack];
        if (where.index < (int)list.size() && list[where.index].first == n) o = list[where.index].second;
        else for (auto& x : list) if (x.first == n) o = x.second;
        return cache[n] = o;
    }
    PdfLexer lex(data, std::min(where.at, data.size()));
    string op;
    PdfObj num = lex.object(&op), gen = lex.object(&op);
    lex.object(&op);
    if (op != "obj" || whole(num, -1) != n) {
        size_t header = data.find("%PDF-");
        if (!header || header == string::npos) { if (op != "obj" || num.kind != PdfObj::Number) throw Fail("The PDF is damaged."); }
        lex.at = std::min(where.at + header, data.size());
        op.clear();
        num = lex.object(&op); gen = lex.object(&op); lex.object(&op);
        if (op != "obj") throw Fail("The PDF is damaged.");
    }
    o = lex.object();
    if (o.dict) {
        lex.skip();
        if (data.compare(lex.at, 6, "stream") == 0) {
            size_t body = lex.at + 6;
            if (body < data.size() && data[body] == '\r') body++;
            if (body < data.size() && data[body] == '\n') body++;
            size_t length = (size_t)std::max(0, whole(at(o, "Length")));
            size_t check = body + length;
            while (check < data.size() && blank(data[check])) check++;
            if (check > data.size() || data.compare(check, 9, "endstream") != 0) {
                size_t e = data.find("endstream", body);
                if (e == string::npos) e = data.size();
                length = e - body;
                if (length && data[body + length - 1] == '\n') length--;
                if (length && data[body + length - 1] == '\r') length--;
            }
            o.stream = true;
            o.from = body;
            o.length = length;
        }
    }
    o.owner = n;
    o.gen = whole(gen);
    if (cryptVersion > 0) decryptAll(o, n, o.gen);
    return cache[n] = o;
}

PdfObj PdfFile::resolve(const PdfObj& o) {
    PdfObj r = o;
    for (int i = 0; i < 20 && r.kind == PdfObj::Ref; i++) r = object((int)r.number);
    return r;
}

PdfObj PdfFile::at(const PdfObj& o, string_view key) {
    if (!o.dict) return PdfObj();
    auto h = o.dict->find(key);
    return h == o.dict->end() ? PdfObj() : resolve(h->second);
}

PdfObj PdfFile::inherited(int index, string_view key) {
    PdfObj node = object(pages.at(index));
    for (int i = 0; i < 60 && node.dict; i++) {
        PdfObj v = at(node, key);
        if (v.kind != PdfObj::Null) return v;
        node = at(node, "Parent");
    }
    return PdfObj();
}

// Locked files

static const char padding[] = "\x28\xBF\x4E\x5E\x4E\x75\x8A\x41\x64\x00\x4E\x56\xFF\xFA\x01\x08\x2E\x2E\x00\xB6\xD0\x68\x3E\x80\x2F\x0C\xA9\xFE\x64\x53\x69\x7A";

static string hashR6(const string& password, const string& salt, const string& extra) {
    string k = crypt::sha256(password + salt + extra);
    for (int i = 0;; i++) {
        string one = password + k + extra, all;
        for (int j = 0; j < 64; j++) all += one;
        string e = crypt::aesEncrypt(string_view(k).substr(0, 16), string_view(k).substr(16, 16), all);
        int sum = 0;
        for (int j = 0; j < 16; j++) sum += (u8)e[j];
        k = sum % 3 == 0 ? crypt::sha256(e) : crypt::sha512(e, sum % 3 == 1);
        if (i >= 63 && (u8)e.back() <= i - 31) return k.substr(0, 32);
    }
}

void PdfFile::unlock() {
    cryptVersion = 0;
    fileKey.clear();
    PdfObj e = at(trailer, "Encrypt");
    if (!e.dict) return;
    int v = whole(at(e, "V")), r = whole(at(e, "R")), bits = whole(at(e, "Length"), 40);
    string o = at(e, "O").text, u = at(e, "U").text;
    aes = v >= 5;
    if (v == 4 || v == 5) {
        string method = at(at(at(e, "CF"), at(e, "StmF").text), "CFM").text;
        if (method == "AESV2" || method == "AESV3") aes = true;
        if (v == 4) bits = 128;
        if (method.empty() || method == "None") return; // streams are not locked
    }
    auto refuse = [&]() { cryptVersion = -1; throw Fail("This PDF needs a password to open. Open it, print it to a new PDF without the password, and import that one."); };
    if (v < 5) {
        if (o.size() < 32 || u.size() < 16) refuse();
        PdfObj id = at(trailer, "ID");
        string first = id.list && !id.list->empty() ? resolve((*id.list)[0]).text : "";
        uint32_t p = (uint32_t)(int64_t)at(e, "P").number;
        string s(padding, 32);
        s += o.substr(0, 32);
        for (int i = 0; i < 4; i++) s += (char)(p >> 8 * i);
        s += first;
        PdfObj meta = at(e, "EncryptMetadata");
        if (r >= 4 && meta.kind == PdfObj::Bool && meta.number == 0) s += "\xFF\xFF\xFF\xFF";
        int n = r >= 3 ? std::min(16, std::max(5, bits / 8)) : 5;
        string k = crypt::md5(s);
        if (r >= 3) for (int i = 0; i < 50; i++) k = crypt::md5(string_view(k).substr(0, n));
        fileKey = k.substr(0, n);
        string proof;
        if (r >= 3) {
            proof = crypt::rc4(fileKey, crypt::md5(string(padding, 32) + first));
            for (int i = 1; i < 20; i++) { string x = fileKey; for (char& c : x) c ^= (char)i; proof = crypt::rc4(x, proof); }
        } else proof = crypt::rc4(fileKey, string(padding, 32));
        if (u.compare(0, 16, proof, 0, 16) != 0) refuse();
    } else {
        string ue = at(e, "UE").text;
        if (u.size() < 48 || ue.size() < 32) refuse();
        string check = u.substr(32, 8), salt = u.substr(40, 8);
        bool ok = (r >= 6 ? hashR6("", check, "") : crypt::sha256(check)) == u.substr(0, 32);
        if (!ok) refuse();
        fileKey = crypt::aesDecrypt(r >= 6 ? hashR6("", salt, "") : crypt::sha256(salt), string(16, '\0'), string_view(ue).substr(0, 32), false);
    }
    cache.clear();
    packs.clear();
    cryptVersion = v;
}

string PdfFile::decrypt(const string& s, int owner, int gen) const {
    string key = fileKey;
    if (cryptVersion < 5) {
        for (int i = 0; i < 3; i++) key += (char)(owner >> 8 * i);
        for (int i = 0; i < 2; i++) key += (char)(gen >> 8 * i);
        if (aes) key += "sAlT";
        key = crypt::md5(key).substr(0, std::min<size_t>(16, fileKey.size() + 5));
    }
    if (!aes) return crypt::rc4(key, s);
    if (s.size() < 32) return "";
    return crypt::aesDecrypt(key, string_view(s).substr(0, 16), string_view(s).substr(16), true);
}

void PdfFile::decryptAll(PdfObj& o, int owner, int gen) const {
    if (o.kind == PdfObj::Text) o.text = decrypt(o.text, owner, gen);
    if (o.list) for (PdfObj& x : *o.list) decryptAll(x, owner, gen);
    if (o.dict) for (auto& x : *o.dict) decryptAll(x.second, owner, gen);
}

// Unpacking streams

static string lzw(const string& s, bool early) {
    string out;
    vector<string> words;
    auto reset = [&]() { words.assign(258, ""); for (int i = 0; i < 256; i++) words[i] = string(1, (char)i); };
    reset();
    int bits = 9;
    uint32_t hold = 0;
    int have = 0;
    string last;
    for (u8 c : s) {
        hold = hold << 8 | c;
        have += 8;
        if (have < bits) continue;
        uint32_t code = hold >> (have - bits) & ((1u << bits) - 1);
        have -= bits;
        if (code == 257) break;
        if (code == 256) { reset(); bits = 9; last.clear(); continue; }
        string now;
        if (code < words.size()) now = words[code];
        else if (!last.empty()) now = last + last[0];
        else break;
        out += now;
        if (!last.empty() && words.size() < 4096) words.push_back(last + now[0]);
        last = now;
        size_t n = words.size() + (early ? 1 : 0);
        bits = n >= 2048 ? 12 : n >= 1024 ? 11 : n >= 512 ? 10 : 9;
        if (out.size() > 512u << 20) break;
    }
    return out;
}

static string ascii85(const string& s) {
    string out;
    uint32_t v = 0;
    int n = 0;
    for (char c : s) {
        if (c == '~') break;
        if (c == 'z' && n == 0) { out.append(4, '\0'); continue; }
        if (c < '!' || c > 'u') continue;
        v = v * 85 + (c - '!');
        if (++n == 5) { for (int i = 3; i >= 0; i--) out += (char)(v >> 8 * i); v = 0; n = 0; }
    }
    if (n > 1) { for (int i = n; i < 5; i++) v = v * 85 + 84; for (int i = 0; i < n - 1; i++) out += (char)(v >> (24 - 8 * i)); }
    return out;
}

static string predict(const string& s, int kind, int colors, int bits, int columns) {
    if (kind < 2 || colors < 1 || colors > 32 || bits < 1 || bits > 16 || columns < 1 || columns > 1 << 24) return s;
    size_t unit = std::max(1, colors * bits / 8), row = ((size_t)columns * colors * bits + 7) / 8;
    string out;
    if (kind == 2) {
        out = s;
        if (bits == 8) for (size_t r = 0; r + row <= out.size(); r += row) for (size_t i = unit; i < row; i++) out[r + i] = (char)(out[r + i] + out[r + i - unit]);
        return out;
    }
    string last(row, '\0'), now;
    for (size_t p = 0; p < s.size(); p += row + 1) {
        int type = s[p];
        now = s.substr(p + 1, row);
        now.resize(row, '\0');
        for (size_t i = 0; i < row; i++) {
            int a = i >= unit ? (u8)now[i - unit] : 0, b = (u8)last[i], c = i >= unit ? (u8)last[i - unit] : 0, add = 0;
            if (type == 1) add = a; else if (type == 2) add = b; else if (type == 3) add = (a + b) / 2;
            else if (type == 4) { int q = a + b - c, x = std::abs(q - a), y = std::abs(q - b), z = std::abs(q - c); add = x <= y && x <= z ? a : y <= z ? b : c; }
            now[i] = (char)(now[i] + add);
        }
        out += now;
        last = now;
    }
    return out;
}

string PdfFile::filter(string s, const PdfObj& o) {
    PdfObj f = at(o, "Filter"), p = at(o, "DecodeParms");
    if (f.kind == PdfObj::Null) f = at(o, "F");
    if (p.kind == PdfObj::Null) p = at(o, "DP");
    vector<PdfObj> names, parms;
    if (f.kind == PdfObj::Name) { names.push_back(f); parms.push_back(p.list && !p.list->empty() ? resolve((*p.list)[0]) : p); }
    else if (f.list) for (size_t i = 0; i < f.list->size() && i < 8; i++) { names.push_back(resolve((*f.list)[i])); parms.push_back(p.list && i < p.list->size() ? resolve((*p.list)[i]) : PdfObj()); }
    for (size_t i = 0; i < names.size(); i++) {
        const string& n = names[i].text;
        const PdfObj& d = parms[i];
        if (n == "FlateDecode" || n == "Fl") s = inflate(s, false, true);
        else if (n == "LZWDecode" || n == "LZW") s = lzw(s, whole(at(d, "EarlyChange"), 1) != 0);
        else if (n == "ASCII85Decode" || n == "A85") { s = ascii85(starts(trim(s.substr(0, 4)), "<~") ? s.substr(s.find("<~") + 2) : s); }
        else if (n == "ASCIIHexDecode" || n == "AHx") { PdfLexer lex(s); string hex = "<" + s; lex.s = hex; s = lex.hexText(); }
        else if (n == "RunLengthDecode" || n == "RL") {
            string out;
            for (size_t k = 0; k < s.size();) { u8 c = s[k++]; if (c == 128) break; if (c < 128) { out += s.substr(k, c + 1); k += c + 1; } else if (k < s.size()) out.append(257 - c, s[k++]); }
            s = out;
        }
        else if (n == "Crypt") {}
        else return s; // a picture
        if (d.dict && (n[0] == 'F' || n[0] == 'L')) s = predict(s, whole(at(d, "Predictor"), 1), whole(at(d, "Colors"), 1), whole(at(d, "BitsPerComponent"), 8), whole(at(d, "Columns"), 1));
    }
    return s;
}

string PdfFile::streamData(const PdfObj& o) {
    if (!o.stream) return "";
    string s = data.substr(o.from, o.length);
    if (cryptVersion > 0 && o.owner && !at(o, "Type").isName("XRef")) s = decrypt(s, o.owner, o.gen);
    return filter(std::move(s), o);
}

// Fonts

/// Reads the "to Unicode" table of a font, or one of its encodings.
struct CMap {
    struct Range { uint32_t from, to; int bytes; string text; uint32_t number; };
    vector<Range> spaces, marks;
    std::map<std::pair<int, uint32_t>, size_t> single;
    bool useful() const { return !marks.empty(); }

    static uint32_t code(const string& s) { uint32_t v = 0; for (u8 c : s) v = v << 8 | c; return v; }

    void add(Range r) { if (r.from == r.to) single[{ r.bytes, r.from }] = marks.size(); marks.push_back(std::move(r)); }

    void read(const string& body) {
        PdfLexer lex(body);
        vector<PdfObj> args;
        while (!lex.end() && marks.size() < 200000) {
            string op;
            size_t was = lex.at;
            PdfObj o = lex.object(&op);
            if (lex.at == was) lex.at++;
            if (op.empty()) { args.push_back(std::move(o)); continue; }
            if (op == "endcodespacerange") for (size_t i = 0; i + 1 < args.size(); i += 2) spaces.push_back({ code(args[i].text), code(args[i + 1].text), (int)args[i].text.size(), "", 0 });
            else if (op == "endbfchar") for (size_t i = 0; i + 1 < args.size(); i += 2) add({ code(args[i].text), code(args[i].text), (int)args[i].text.size(), args[i + 1].text, 0 });
            else if (op == "endbfrange") for (size_t i = 0; i + 2 < args.size(); i += 3) {
                uint32_t a = code(args[i].text), b = code(args[i + 1].text);
                int n = (int)args[i].text.size();
                if (args[i + 2].list) { for (size_t k = 0; k < args[i + 2].list->size() && a + k <= b; k++) add({ (uint32_t)(a + k), (uint32_t)(a + k), n, (*args[i + 2].list)[k].text, 0 }); }
                else add({ a, b, n, args[i + 2].text, 0 });
            }
            else if (op == "endcidchar") for (size_t i = 0; i + 1 < args.size(); i += 2) add({ code(args[i].text), code(args[i].text), (int)args[i].text.size(), "", (uint32_t)whole(args[i + 1]) });
            else if (op == "endcidrange") for (size_t i = 0; i + 2 < args.size(); i += 3) add({ code(args[i].text), code(args[i + 1].text), (int)args[i].text.size(), "", (uint32_t)whole(args[i + 2]) });
            args.clear();
        }
    }

    const Range* find(uint32_t c, int bytes) const {
        auto h = single.find({ bytes, c });
        if (h != single.end()) return &marks[h->second];
        for (const Range& r : marks) if (r.bytes == bytes && c >= r.from && c <= r.to) return &r;
        // Some writers give one-byte codes for two-byte fonts.
        for (const Range& r : marks) if (r.bytes != bytes && c >= r.from && c <= r.to) return &r;
        return nullptr;
    }

    bool text(uint32_t c, int bytes, string& out) const {
        const Range* r = find(c, bytes);
        if (!r || r->text.empty()) return false;
        string t = r->text;
        if (t.size() == 1) t = string(1, '\0') + t;
        uint32_t add = c - r->from;
        uint32_t low = ((u8)t[t.size() - 2] << 8 | (u8)t[t.size() - 1]) + add;
        t[t.size() - 2] = (char)(low >> 8);
        t[t.size() - 1] = (char)low;
        string s = fromUtf16(t, true);
        s.erase(std::remove(s.begin(), s.end(), '\0'), s.end());
        if (s.empty()) return false;
        out = s;
        return true;
    }
};

struct PdfFont {
    bool wide = false;         // two-byte codes
    bool identity = true;
    string text[256];          // for simple fonts
    std::map<uint32_t, double> widths;
    double missing = 0.5;
    CMap toUnicode, encoding;
    std::map<uint32_t, uint32_t> glyphToUnicode; // from the font program itself
    double scale = 0.001;      // Type 3 fonts have a size of their own
};

static uint32_t be(const string& s, size_t at, int n) { uint32_t v = 0; for (int i = 0; i < n; i++) v = v << 8 | (at + i < s.size() ? (u8)s[at + i] : 0); return v; }

/// When a font has no table to Unicode, its own character map can often be read backwards.
static void readTrueType(const string& f, std::map<uint32_t, uint32_t>& out) {
    if (f.size() < 12) return;
    size_t cmap = 0;
    for (uint32_t i = 0, n = be(f, 4, 2); i < n && i < 64; i++) if (f.compare(12 + i * 16, 4, "cmap") == 0) cmap = be(f, 12 + i * 16 + 8, 4);
    if (!cmap) return;
    for (uint32_t i = 0, n = be(f, cmap + 2, 2); i < n && i < 20; i++) {
        uint32_t platform = be(f, cmap + 4 + i * 8, 2), kind = be(f, cmap + 6 + i * 8, 2);
        size_t t = cmap + be(f, cmap + 8 + i * 8, 4);
        if (!(platform == 0 || (platform == 3 && (kind == 1 || kind == 10)))) continue;
        uint32_t format = be(f, t, 2);
        if (format == 4) {
            uint32_t segs = be(f, t + 6, 2) / 2;
            for (uint32_t s = 0; s < segs; s++) {
                uint32_t end = be(f, t + 14 + s * 2, 2), start = be(f, t + 16 + segs * 2 + s * 2, 2), delta = be(f, t + 16 + segs * 4 + s * 2, 2);
                size_t ro = t + 16 + segs * 6 + s * 2;
                uint32_t range = be(f, ro, 2);
                for (uint32_t c = start; c <= end && c != 0xFFFF; c++) {
                    uint32_t g = range ? be(f, ro + range + (c - start) * 2, 2) : c;
                    if (g || !range) g = (g + delta) & 0xFFFF;
                    if (g) out.emplace(g, c);
                }
            }
        } else if (format == 12) {
            for (uint32_t g = 0, groups = std::min<uint32_t>(be(f, t + 12, 4), 20000); g < groups; g++) {
                uint32_t a = be(f, t + 16 + g * 12, 4), b = be(f, t + 20 + g * 12, 4), id = be(f, t + 24 + g * 12, 4);
                for (uint32_t c = a; c <= b && c - a < 70000; c++) out.emplace(id + c - a, c);
            }
        }
    }
}

struct Matrix {
    double a = 1, b = 0, c = 0, d = 1, e = 0, f = 0;
    Matrix operator*(const Matrix& m) const { return { a * m.a + b * m.c, a * m.b + b * m.d, c * m.a + d * m.c, c * m.b + d * m.d, e * m.a + f * m.c + m.e, e * m.b + f * m.d + m.f }; }
    void apply(double x, double y, double& u, double& v) const { u = a * x + c * y + e; v = b * x + d * y + f; }
};

struct Glyph { string text; double x0, x1, y, size, dx, dy; bool gapBefore; };

/// Runs the drawing commands of a page and notes where text and boxes land.
struct PdfPainter {
    PdfFile& pdf;
    vector<Glyph> glyphs;
    vector<PdfRect> dots, lines;
    double images = 0;
    std::map<string, std::shared_ptr<PdfFont>> fonts;
    long budget = 4000000;

    struct State { Matrix ctm; std::shared_ptr<PdfFont> font; double size = 0, chars = 0, words = 0, stretch = 1, lead = 0, rise = 0; bool dark = true; } st;
    vector<State> stack;
    Matrix tm, line;

    explicit PdfPainter(PdfFile& f) : pdf(f) {}

    std::shared_ptr<PdfFont> loadFont(const PdfObj& f) {
        auto font = std::make_shared<PdfFont>();
        if (!f.dict) return font;
        PdfObj tu = pdf.at(f, "ToUnicode");
        if (tu.stream) try { font->toUnicode.read(pdf.streamData(tu)); } catch (const Fail&) {}
        string sub = pdf.at(f, "Subtype").text;
        if (sub == "Type0") {
            font->wide = true;
            PdfObj enc = pdf.at(f, "Encoding"), kids = pdf.at(f, "DescendantFonts");
            if (enc.stream) { font->identity = false; try { font->encoding.read(pdf.streamData(enc)); } catch (const Fail&) {} }
            PdfObj d = kids.list && !kids.list->empty() ? pdf.resolve((*kids.list)[0]) : kids;
            font->missing = d.dict && d.dict->count("DW") ? pdf.at(d, "DW").number / 1000 : 1;
            PdfObj w = pdf.at(d, "W");
            if (w.list) for (size_t i = 0; i + 1 < w.list->size();) {
                int first = whole(pdf.resolve((*w.list)[i]));
                PdfObj next = pdf.resolve((*w.list)[i + 1]);
                if (next.list) { for (size_t k = 0; k < next.list->size(); k++) font->widths[first + (int)k] = pdf.resolve((*next.list)[k]).number / 1000; i += 2; }
                else if (i + 2 < w.list->size()) { double v = pdf.resolve((*w.list)[i + 2]).number / 1000; for (int c = first; c <= whole(next) && c - first < 70000; c++) font->widths[c] = v; i += 3; }
                else break;
            }
            if (!font->toUnicode.useful()) {
                PdfObj file = pdf.at(pdf.at(d, "FontDescriptor"), "FontFile2");
                PdfObj map = pdf.at(d, "CIDToGIDMap");
                if (file.stream) {
                    std::map<uint32_t, uint32_t> glyph;
                    try { readTrueType(pdf.streamData(file), glyph); } catch (const Fail&) {}
                    if (map.stream) { string m = pdf.streamData(map); for (size_t c = 0; c * 2 + 1 < m.size(); c++) { auto h = glyph.find(be(m, c * 2, 2)); if (h != glyph.end()) font->glyphToUnicode[(uint32_t)c] = h->second; } }
                    else font->glyphToUnicode = glyph;
                }
            }
            return font;
        }
        PdfObj enc = pdf.at(f, "Encoding"), desc = pdf.at(f, "FontDescriptor");
        string base = enc.kind == PdfObj::Name ? enc.text : pdf.at(enc, "BaseEncoding").text;
        string name = pdf.at(f, "BaseFont").text;
        bool symbol = has(name, "Symbol") || has(name, "Dingbats") || has(name, "Wingdings");
        for (int c = 0; c < 256; c++) {
            uint32_t u = base == "MacRomanEncoding" ? glyphs::macRoman((u8)c) : base.empty() && sub == "Type1" && !enc.dict ? glyphs::standard((u8)c) : cp1252((u8)c);
            if (symbol && base.empty()) u = c < 32 || c > 126 ? 0x2022 : c;
            if (u >= 32) appendUtf8(font->text[c], u);
        }
        PdfObj diff = pdf.at(enc, "Differences");
        if (diff.list) {
            int c = 0;
            for (const PdfObj& raw : *diff.list) {
                PdfObj x = pdf.resolve(raw);
                if (x.kind == PdfObj::Number) c = whole(x);
                else if (x.kind == PdfObj::Name) { if (c >= 0 && c < 256) { string t = glyphs::text(x.text); if (!t.empty()) font->text[c] = t; } c++; }
            }
        }
        PdfObj w = pdf.at(f, "Widths");
        int first = whole(pdf.at(f, "FirstChar"));
        double unit = 0.001;
        if (sub == "Type3") { PdfObj m = pdf.at(f, "FontMatrix"); if (m.list && !m.list->empty()) unit = std::fabs(pdf.resolve((*m.list)[0]).number); if (unit == 0) unit = 0.001; }
        if (w.list) for (size_t i = 0; i < w.list->size(); i++) font->widths[first + (int)i] = pdf.resolve((*w.list)[i]).number * unit;
        else for (int c = 0; c < 256; c++) font->widths[c] = glyphs::helvetica((u8)c, has(name, "Bold")) / 1000.0;
        font->missing = desc.dict ? pdf.at(desc, "MissingWidth").number * unit : 0;
        return font;
    }

    void show(const string& s) {
        if (!st.font || st.size == 0) return;
        PdfFont& f = *st.font;
        for (size_t i = 0; i < s.size() && budget > 0;) {
            budget--;
            uint32_t code = 0;
            int bytes = 1;
            if (f.wide) {
                bytes = 2;
                if (!f.identity && !f.encoding.spaces.empty()) {
                    uint32_t v = 0;
                    for (int n = 1; n <= 4 && i + n <= s.size(); n++) { v = v << 8 | (u8)s[i + n - 1]; bool fits = false; for (auto& r : f.encoding.spaces) if (r.bytes == n && v >= r.from && v <= r.to) fits = true; if (fits) { bytes = n; break; } }
                }
                for (int n = 0; n < bytes; n++) code = code << 8 | (i + n < s.size() ? (u8)s[i + n] : 0);
            } else code = (u8)s[i];
            i += bytes;
            uint32_t cid = code;
            if (f.wide && !f.identity) if (auto r = f.encoding.find(code, bytes)) cid = r->number + (code - r->from);
            string text;
            if (!f.toUnicode.text(code, bytes, text)) {
                if (f.wide) { auto h = f.glyphToUnicode.find(cid); if (h != f.glyphToUnicode.end()) appendUtf8(text, h->second); }
                else text = f.text[code & 255];
            }
            auto w = f.widths.find(cid);
            double width = w == f.widths.end() ? f.missing : w->second;
            double go = (width * st.size + st.chars + (!f.wide && code == 32 ? st.words : 0)) * st.stretch;
            Matrix m = Matrix{ st.size * st.stretch, 0, 0, st.size, 0, st.rise } * tm * st.ctm;
            double x0, y0, x1, y1;
            m.apply(0, 0, x0, y0);
            m.apply(width, 0, x1, y1);
            double size = std::hypot(m.c, m.d);
            if (!text.empty() && size > 0.5 && size < 500) {
                double along = std::hypot(m.a, m.b);
                glyphs.push_back({ text, x0, x1, y0, size, along ? m.a / along : 1, along ? m.b / along : 0, false });
                glyphs.back().y = y0;
                if (std::fabs(glyphs.back().dy) > 0.7) { glyphs.back().x1 = y1; } // turned text: keeps where it ends along the line
            }
            tm = Matrix{ 1, 0, 0, 1, go, 0 } * tm;
        }
    }

    struct Path { double x0 = 1e9, y0 = 1e9, x1 = -1e9, y1 = -1e9; int curves = 0, points = 0; vector<PdfRect> segments; double cx = 0, cy = 0, sx = 0, sy = 0; } path;

    void point(double x, double y) { path.x0 = std::min(path.x0, x); path.x1 = std::max(path.x1, x); path.y0 = std::min(path.y0, y); path.y1 = std::max(path.y1, y); path.points++; }
    void lineTo(double x, double y) { if (path.segments.size() < 5000) path.segments.push_back({ path.cx, path.cy, x, y }); path.cx = x; path.cy = y; }

    void paint(bool fill, bool stroke) {
        if (path.points) {
            double w = path.x1 - path.x0, h = path.y1 - path.y0;
            if (fill && st.dark && path.curves >= 4 && w > 1.5 && w < 8 && std::fabs(w - h) < 0.8 && dots.size() < 5000) dots.push_back({ path.x0, path.y0, path.x1, path.y1 });
            if (stroke) for (auto& s : path.segments) if ((std::fabs(s.x0 - s.x1) < 0.6) != (std::fabs(s.y0 - s.y1) < 0.6) && lines.size() < 50000) lines.push_back(s);
            if (fill && (w < 1.6 || h < 1.6) && (w > 4 || h > 4) && lines.size() < 50000) lines.push_back({ path.x0, path.y0, w < h ? path.x0 : path.x1, w < h ? path.y1 : path.y0 });
        }
        path = Path();
    }

    void run(const string& body, const PdfObj& resources, int depth) {
        PdfLexer lex(body);
        vector<PdfObj> a;
        size_t floor = stack.size();
        auto n = [&](size_t i) { return i < a.size() ? a[i].number : 0.0; };
        auto go = [&](double x, double y) { double u, v; st.ctm.apply(x, y, u, v); return std::make_pair(u, v); };
        while (!lex.end() && budget-- > 0) {
            string op;
            size_t was = lex.at;
            PdfObj o = lex.object(&op);
            if (lex.at == was) { lex.at++; continue; }
            if (op.empty()) { a.push_back(std::move(o)); if (a.size() > 2000) a.erase(a.begin(), a.begin() + 1000); continue; }
            if (op == "q") { if (stack.size() < 1000) stack.push_back(st); }
            else if (op == "Q") { if (stack.size() > floor) { st = stack.back(); stack.pop_back(); } }
            else if (op == "cm" && a.size() >= 6) st.ctm = Matrix{ n(0), n(1), n(2), n(3), n(4), n(5) } * st.ctm;
            else if (op == "BT") tm = line = Matrix();
            else if (op == "Tf" && a.size() >= 2) {
                PdfObj list = pdf.at(resources, "Font");
                string key = a[0].text;
                PdfObj ref;
                if (list.dict && list.dict->count(key)) ref = (*list.dict)[key];
                string id = ref.kind == PdfObj::Ref ? "#" + std::to_string((int)ref.number) : key + "@" + std::to_string(depth);
                auto& f = fonts[id];
                if (!f) f = loadFont(pdf.resolve(ref));
                st.font = f;
                st.size = n(1);
            }
            else if (op == "Td") tm = line = Matrix{ 1, 0, 0, 1, n(0), n(1) } * line;
            else if (op == "TD") { st.lead = -n(1); tm = line = Matrix{ 1, 0, 0, 1, n(0), n(1) } * line; }
            else if (op == "Tm" && a.size() >= 6) tm = line = Matrix{ n(0), n(1), n(2), n(3), n(4), n(5) };
            else if (op == "T*") tm = line = Matrix{ 1, 0, 0, 1, 0, -st.lead } * line;
            else if (op == "Tc") st.chars = n(0);
            else if (op == "Tw") st.words = n(0);
            else if (op == "Tz") st.stretch = n(0) / 100;
            else if (op == "TL") st.lead = n(0);
            else if (op == "Ts") st.rise = n(0);
            else if (op == "Tj") { if (!a.empty()) show(a.back().text); }
            else if (op == "'" || op == "\"") {
                if (op == "\"" && a.size() >= 3) { st.words = n(0); st.chars = n(1); }
                tm = line = Matrix{ 1, 0, 0, 1, 0, -st.lead } * line;
                if (!a.empty()) show(a.back().text);
            }
            else if (op == "TJ") {
                if (!a.empty() && a.back().list) for (const PdfObj& x : *a.back().list) {
                    if (x.kind == PdfObj::Text) show(x.text);
                    else if (x.kind == PdfObj::Number) tm = Matrix{ 1, 0, 0, 1, -x.number / 1000 * st.size * st.stretch, 0 } * tm;
                }
            }
            else if (op == "m" || op == "l") { auto p = go(n(0), n(1)); point(p.first, p.second); if (op == "m") { path.cx = path.sx = p.first; path.cy = path.sy = p.second; } else lineTo(p.first, p.second); }
            else if (op == "c" || op == "v" || op == "y") { path.curves++; for (size_t i = 0; i + 1 < a.size(); i += 2) { auto p = go(n(i), n(i + 1)); point(p.first, p.second); path.cx = p.first; path.cy = p.second; } }
            else if (op == "h") lineTo(path.sx, path.sy);
            else if (op == "re" && a.size() >= 4) {
                auto p = go(n(0), n(1)), q = go(n(0) + n(2), n(1) + n(3));
                point(p.first, p.second); point(q.first, q.second);
                if (path.segments.size() < 5000) { path.segments.push_back({ p.first, p.second, q.first, p.second }); path.segments.push_back({ q.first, p.second, q.first, q.second }); path.segments.push_back({ q.first, q.second, p.first, q.second }); path.segments.push_back({ p.first, q.second, p.first, p.second }); }
                path.sx = path.cx = p.first; path.sy = path.cy = p.second;
            }
            else if (op == "f" || op == "F" || op == "f*") paint(true, false);
            else if (op == "S" || op == "s") paint(false, true);
            else if (op == "B" || op == "B*" || op == "b" || op == "b*") paint(true, true);
            else if (op == "n") paint(false, false);
            else if (op == "g") st.dark = n(0) < 0.5;
            else if (op == "rg" || op == "k" || op == "sc" || op == "scn") {
                if (a.size() == 1) st.dark = n(0) < 0.5;
                else if (a.size() == 3) st.dark = n(0) + n(1) + n(2) < 1.5;
                else if (a.size() == 4) st.dark = n(3) > 0.5 || n(0) + n(1) + n(2) > 1.5;
            }
            else if (op == "Do" && !a.empty()) {
                PdfObj x = pdf.at(pdf.at(resources, "XObject"), a[0].text);
                string kind = pdf.at(x, "Subtype").text;
                if (kind == "Image") {
                    double x0, y0, x1, y1;
                    st.ctm.apply(0, 0, x0, y0);
                    st.ctm.apply(1, 1, x1, y1);
                    images += std::fabs((x1 - x0) * (y1 - y0));
                } else if (kind == "Form" && depth < 12) {
                    State keep = st;
                    Matrix tk = tm, lk = line;
                    PdfObj m = pdf.at(x, "Matrix"), own = pdf.at(x, "Resources");
                    if (m.list && m.list->size() >= 6) { double v[6]; for (int i = 0; i < 6; i++) v[i] = pdf.resolve((*m.list)[i]).number; st.ctm = Matrix{ v[0], v[1], v[2], v[3], v[4], v[5] } * st.ctm; }
                    try { run(pdf.streamData(x), own.dict ? own : resources, depth + 1); } catch (const Fail&) {}
                    st = keep;
                    tm = tk;
                    line = lk;
                }
            }
            else if (op == "BI") { // a small picture inside the page
                size_t e = lex.at;
                for (;;) {
                    e = lex.s.find("EI", e);
                    if (e == string_view::npos) { lex.at = lex.s.size(); break; }
                    if (blank(lex.s[e - 1]) && (e + 2 >= lex.s.size() || blank(lex.s[e + 2]))) { lex.at = e + 2; break; }
                    e += 2;
                }
            }
            a.clear();
        }
        if (stack.size() > floor) { st = stack[floor]; stack.resize(floor); }
    }
};

bool PdfPage::scanned() const {
    int letters = 0;
    for (const PdfWord& w : words) for (char c : w.text) letters += isAlnum(c);
    return letters < 40 && (images > 0.3 || letters < 8);
}

PdfPage PdfFile::page(int index) {
    PdfObj p = object(pages.at(index));
    PdfPainter paint(*this);
    PdfObj box = inherited(index, "CropBox");
    if (!box.list || box.list->size() < 4) box = inherited(index, "MediaBox");
    double b[4] = { 0, 0, 595, 842 };
    if (box.list && box.list->size() >= 4) for (int i = 0; i < 4; i++) b[i] = resolve((*box.list)[i]).number;
    if (b[0] > b[2]) std::swap(b[0], b[2]);
    if (b[1] > b[3]) std::swap(b[1], b[3]);
    if (b[2] - b[0] < 1 || b[3] - b[1] < 1) { b[0] = b[1] = 0; b[2] = 595; b[3] = 842; }
    string body;
    PdfObj c = at(p, "Contents");
    if (c.stream) body = streamData(c);
    else if (c.list) for (const PdfObj& x : *c.list) { PdfObj s = resolve(x); if (s.stream) body += streamData(s) + "\n"; }
    PdfObj resources = inherited(index, "Resources");
    paint.run(body, resources, 0);
    // Filled form fields keep what was typed in their appearance.
    PdfObj notes = at(p, "Annots");
    if (notes.list) for (const PdfObj& x : *notes.list) {
        PdfObj an = resolve(x);
        if (!at(an, "Subtype").isName("Widget") || (whole(at(an, "F")) & 2)) continue;
        PdfObj look = at(at(an, "AP"), "N"), rect = at(an, "Rect");
        if (look.dict && !look.stream) look = at(look, at(an, "AS").text);
        if (!look.stream || !rect.list || rect.list->size() < 4) continue;
        PdfObj bb = at(look, "BBox");
        double x0 = resolve((*rect.list)[0]).number, y0 = resolve((*rect.list)[1]).number, bx = 0, by = 0;
        if (bb.list && bb.list->size() >= 4) { bx = resolve((*bb.list)[0]).number; by = resolve((*bb.list)[1]).number; }
        paint.st = PdfPainter::State();
        paint.st.ctm = { 1, 0, 0, 1, x0 - bx, y0 - by };
        try { paint.run(streamData(look), at(look, "Resources"), 1); } catch (const Fail&) {}
    }

    int turn = ((whole(inherited(index, "Rotate")) % 360) + 360) % 360;
    // The page is read along the direction of its text, even when it was saved lying on its side.
    size_t ways[4] = {};
    for (const Glyph& g : paint.glyphs) ways[g.dy > 0.7 ? 1 : g.dy < -0.7 ? 3 : g.x1 < g.x0 ? 2 : 0]++;
    size_t most = std::max({ ways[0], ways[1], ways[2], ways[3] });
    if (most > 0 && most > paint.glyphs.size() / 2) turn = 90 * (int)(std::find(ways, ways + 4, most) - ways);
    PdfPage out;
    double w = b[2] - b[0], h = b[3] - b[1];
    out.width = turn % 180 ? h : w;
    out.height = turn % 180 ? w : h;
    auto place = [&](double x, double y, double& u, double& v) {
        x -= b[0]; y -= b[1];
        if (turn == 90) { u = y; v = x; } else if (turn == 180) { u = w - x; v = y; } else if (turn == 270) { u = h - y; v = w - x; } else { u = x; v = h - y; }
    };
    auto rect = [&](const PdfRect& r) { PdfRect q; place(r.x0, r.y0, q.x0, q.y0); place(r.x1, r.y1, q.x1, q.y1); if (q.x0 > q.x1) std::swap(q.x0, q.x1); if (q.y0 > q.y1) std::swap(q.y0, q.y1); return q; };
    for (auto& r : paint.dots) out.dots.push_back(rect(r));
    for (auto& r : paint.lines) out.lines.push_back(rect(r));
    out.images = std::min(1.0, paint.images / (w * h));

    struct Mark { double x0, x1, y, size; const string* text; };
    vector<Mark> marks;
    for (const Glyph& g : paint.glyphs) {
        bool sideways = std::fabs(g.dy) > 0.7;
        if (sideways != (turn % 180 != 0)) continue;
        double x0, y0, x1, y1;
        place(g.x0, g.y, x0, y0);
        if (sideways) place(g.x0, g.x1, x1, y1); else place(g.x1, g.y, x1, y1);
        if (x1 < x0) std::swap(x0, x1);
        marks.push_back({ x0, x1, y0, g.size, &g.text });
    }
    // Rows of letters that share a base line
    std::stable_sort(marks.begin(), marks.end(), [](const Mark& a, const Mark& b) { return a.y < b.y; });
    vector<vector<Mark>> rows;
    for (const Mark& m : marks) {
        if (!rows.empty() && std::fabs(rows.back().back().y - m.y) < std::max(0.6, std::min(rows.back().back().size, m.size) * 0.12)) rows.back().push_back(m);
        else rows.push_back({ m });
    }
    for (auto& row : rows) {
        std::stable_sort(row.begin(), row.end(), [](const Mark& a, const Mark& b) { return a.x0 < b.x0; });
        PdfWord* word = nullptr;
        bool space = true;
        double lastX = -1e9;
        const string* last = nullptr;
        for (const Mark& m : row) {
            bool gap = trim(*m.text).empty();
            if (!gap && last && *last == *m.text && std::fabs(lastX - m.x0) < m.size * 0.06) continue; // printed twice to look bold
            if (gap) { space = true; continue; }
            last = m.text;
            lastX = m.x0;
            if (space || !word || m.x0 - word->right > m.size * 0.22 || m.x0 < word->left - 1) { out.words.push_back({ *m.text, m.x0, m.x1, m.y - m.size * 0.75, m.y + m.size * 0.22, m.y, m.size }); word = &out.words.back(); }
            else { word->text += *m.text; word->right = std::max(word->right, m.x1); word->top = std::min(word->top, m.y - m.size * 0.75); }
            space = false;
        }
    }
    return out;
}

} // namespace aoc
