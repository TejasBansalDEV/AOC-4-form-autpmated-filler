#include "draw.h"
#include "../core/zip.h"
#include "../read/glyphs.h"
#include "../read/pdf.h"

#include <algorithm>
#include <cmath>

namespace aoc {

/// Letters as the fonts of every PDF reader have them. Others become a question mark.
static string winAnsi(const string& s) {
    static const std::map<uint32_t, unsigned char> high = {
        { 0x20AC, 128 }, { 0x201A, 130 }, { 0x192, 131 }, { 0x201E, 132 }, { 0x2026, 133 }, { 0x2020, 134 }, { 0x2021, 135 }, { 0x2C6, 136 }, { 0x2030, 137 }, { 0x160, 138 }, { 0x2039, 139 }, { 0x152, 140 }, { 0x17D, 142 },
        { 0x2018, 145 }, { 0x2019, 146 }, { 0x201C, 147 }, { 0x201D, 148 }, { 0x2022, 149 }, { 0x2013, 150 }, { 0x2014, 151 }, { 0x2DC, 152 }, { 0x2122, 153 }, { 0x161, 154 }, { 0x203A, 155 }, { 0x153, 156 }, { 0x17E, 158 }, { 0x178, 159 }, { 0x2212, '-' }, { 0x2010, '-' }, { 0x2011, '-' }, { 0xA0, ' ' }
    };
    string r;
    for (size_t i = 0; i < s.size();) {
        uint32_t c = nextChar(s, i);
        if (c == 0x20B9) { r += "Rs."; continue; }
        auto h = high.find(c);
        if (h != high.end()) r += (char)h->second;
        else if (c >= 32 && c < 127) r += (char)c;
        else if (c >= 0xA1 && c <= 0xFF) r += (char)c;
        else if (c == '\t' || c == '\n') r += ' ';
        else r += '?';
    }
    return r;
}

double textWidth(const string& s, double size, bool bold) {
    double w = 0;
    for (char c : winAnsi(s)) w += glyphs::helvetica((unsigned char)c, bold);
    return w * size / 1000;
}

vector<string> wrapText(const string& text, double width, double size, bool bold) {
    vector<string> lines;
    for (const string& para : split(text, '\n')) {
        string line;
        for (string word : split(squeeze(para), ' ')) {
            if (word.empty()) continue;
            string longer = line.empty() ? word : line + " " + word;
            if (textWidth(longer, size, bold) <= width) { line = longer; continue; }
            if (!line.empty()) lines.push_back(line);
            // A word that is too long for a line, such as an e-mail address
            while (textWidth(word, size, bold) > width && word.size() > 1) {
                size_t n = word.size();
                while (n > 1 && textWidth(word.substr(0, n), size, bold) > width) n--;
                while (n > 1 && ((unsigned char)word[n] & 0xC0) == 0x80) n--;
                lines.push_back(word.substr(0, n));
                word = word.substr(n);
            }
            line = word;
        }
        lines.push_back(line);
    }
    while (lines.size() > 1 && lines.back().empty()) lines.pop_back();
    return lines;
}

static string n2(double v) {
    char b[32];
    snprintf(b, sizeof b, "%.2f", v);
    string s = b;
    while (s.back() == '0') s.pop_back();
    if (s.back() == '.') s.pop_back();
    return s == "-0" ? "0" : s;
}

static string literal(const string& s) {
    string r = "(";
    for (char c : winAnsi(s)) { if (c == '(' || c == ')' || c == '\\') r += '\\'; r += c; }
    return r + ")";
}

/// Drawing commands. Fonts are called A0, A1 and A2.
static string commands(const Page& p) {
    string s;
    unsigned fill = 0, stroke = 0;
    double pen = -1;
    auto color = [&](unsigned c, bool line) {
        unsigned& now = line ? stroke : fill;
        if (now == c) return;
        now = c;
        s += n2((c >> 16 & 255) / 255.0) + " " + n2((c >> 8 & 255) / 255.0) + " " + n2((c & 255) / 255.0) + (line ? " RG\n" : " rg\n");
    };
    auto width = [&](double w) { if (pen != w) { pen = w; s += n2(w) + " w\n"; } };
    auto circle = [&](double x, double y, double r) {
        double k = r * 0.5523;
        s += n2(x + r) + " " + n2(y) + " m " + n2(x + r) + " " + n2(y + k) + " " + n2(x + k) + " " + n2(y + r) + " " + n2(x) + " " + n2(y + r) + " c " + n2(x - k) + " " + n2(y + r) + " " + n2(x - r) + " " + n2(y + k) + " " + n2(x - r) + " " + n2(y) + " c " +
            n2(x - r) + " " + n2(y - k) + " " + n2(x - k) + " " + n2(y - r) + " " + n2(x) + " " + n2(y - r) + " c " + n2(x + k) + " " + n2(y - r) + " " + n2(x + r) + " " + n2(y - k) + " " + n2(x + r) + " " + n2(y) + " c ";
    };
    for (const Op& o : p.ops) {
        double y = p.height - o.y;
        switch (o.kind) {
        case Op::Text: if (o.text.empty()) break; color(o.color, false); s += "BT /A" + std::to_string(o.style) + " " + n2(o.size) + " Tf " + n2(o.x) + " " + n2(y) + " Td " + literal(o.text) + " Tj ET\n"; break;
        case Op::Line: color(o.color, true); width(o.size); s += n2(o.x) + " " + n2(y) + " m " + n2(o.x2) + " " + n2(p.height - o.y2) + " l S\n"; break;
        case Op::Rect: color(o.color, true); width(o.size); s += n2(o.x) + " " + n2(p.height - o.y2) + " " + n2(o.x2 - o.x) + " " + n2(o.y2 - o.y) + " re S\n"; break;
        case Op::Fill: color(o.color, false); s += n2(o.x) + " " + n2(p.height - o.y2) + " " + n2(o.x2 - o.x) + " " + n2(o.y2 - o.y) + " re f\n"; break;
        case Op::Ring: color(o.color, true); width(0.7); circle(o.x, y, o.size); s += "s\n"; break;
        case Op::Dot: color(o.color, false); circle(o.x, y, o.size); s += "f\n"; break;
        }
    }
    return s;
}

static const char* const fontNames[] = { "Helvetica", "Helvetica-Bold", "Helvetica-Oblique" };

string makePdf(const vector<Page>& pages, const string& title) {
    string out = "%PDF-1.5\n%\xE2\xE3\xCF\xD3\n";
    vector<size_t> at(1, 0);
    auto object = [&](const string& body) { at.push_back(out.size()); out += std::to_string(at.size() - 1) + " 0 obj\n" + body + "\nendobj\n"; };
    // 1 catalog, 2 pages, 3 to 5 fonts, 6 details, then two for every page
    object("<</Type/Catalog/Pages 2 0 R/Lang(en-IN)/ViewerPreferences<</DisplayDocTitle true>>>>");
    string kids;
    for (size_t i = 0; i < pages.size(); i++) kids += std::to_string(7 + i * 2) + " 0 R ";
    object("<</Type/Pages/Count " + std::to_string(pages.size()) + "/Kids[" + kids + "]>>");
    for (const char* f : fontNames) object(string("<</Type/Font/Subtype/Type1/BaseFont/") + f + "/Encoding/WinAnsiEncoding>>");
    object("<</Title" + literal(title) + "/Creator(AOC-4 Filler)/Producer(AOC-4 Filler)>>");
    for (size_t i = 0; i < pages.size(); i++) {
        object("<</Type/Page/Parent 2 0 R/MediaBox[0 0 " + n2(pages[i].width) + " " + n2(pages[i].height) + "]/Resources<</Font<</A0 3 0 R/A1 4 0 R/A2 5 0 R>>>>/Contents " + std::to_string(8 + i * 2) + " 0 R>>");
        string body = deflate(commands(pages[i]), false);
        object("<</Length " + std::to_string(body.size()) + "/Filter/FlateDecode>>\nstream\n" + body + "\nendstream");
    }
    size_t table = out.size();
    out += "xref\n0 " + std::to_string(at.size()) + "\n0000000000 65535 f \n";
    for (size_t i = 1; i < at.size(); i++) { char b[24]; snprintf(b, sizeof b, "%010u 00000 n \n", (unsigned)at[i]); out += b; }
    return out + "trailer\n<</Size " + std::to_string(at.size()) + "/Root 1 0 R/Info 6 0 R>>\nstartxref\n" + std::to_string(table) + "\n%%EOF\n";
}

/// A PDF object as it stands in a file. Strings are written as hex, so no letter needs care.
static string written(const PdfObj& o) {
    switch (o.kind) {
    case PdfObj::Null: return "null";
    case PdfObj::Bool: return o.number != 0 ? "true" : "false";
    case PdfObj::Number: { char b[32]; snprintf(b, sizeof b, "%.6f", o.number); string s = b; while (s.back() == '0') s.pop_back(); if (s.back() == '.') s.pop_back(); return s; }
    case PdfObj::Text: { string s = "<"; for (char c : o.text) { char b[4]; snprintf(b, sizeof b, "%02X", (unsigned char)c); s += b; } return s + ">"; }
    case PdfObj::Name: { string s = "/"; for (char c : o.text) { if (isAlnum(c) || c == '-' || c == '_' || c == '.' || c == '+' || c == '*') s += c; else { char b[8]; snprintf(b, sizeof b, "#%02X", (unsigned char)c); s += b; } } return s; }
    case PdfObj::Ref: return std::to_string((int)o.number) + " " + std::to_string(o.gen) + " R";
    case PdfObj::List: { string s = "["; if (o.list) for (auto& x : *o.list) s += written(x) + " "; return s + "]"; }
    case PdfObj::Dict: { string s = "<<"; if (o.dict) for (auto& x : *o.dict) { PdfObj name; name.kind = PdfObj::Name; name.text = x.first; s += written(name) + " " + written(x.second); } return s + ">>"; }
    }
    return "null";
}

string writeOnPdf(const string& bytes, const vector<Page>& pages) {
    PdfFile pdf(bytes);
    string out = bytes;
    if (out.back() != '\n') out += '\n';
    std::map<int, size_t> at;
    int next = pdf.nextNumber();
    auto object = [&](int number, const string& body) { at[number] = out.size(); out += std::to_string(number) + " 0 obj\n" + body + "\nendobj\n"; };
    auto stream = [&](const string& data) { string z = deflate(data, false); int n = next++; object(n, "<</Length " + std::to_string(z.size()) + "/Filter/FlateDecode>>\nstream\n" + z + "\nendstream"); return n; };
    auto ref = [](int n) { PdfObj o; o.kind = PdfObj::Ref; o.number = n; return o; };
    int fonts[3];
    for (int i = 0; i < 3; i++) { fonts[i] = next++; object(fonts[i], string("<</Type/Font/Subtype/Type1/BaseFont/") + fontNames[i] + "/Encoding/WinAnsiEncoding>>"); }
    // What the page draws itself is wrapped, so that its scale does not touch ours.
    int before = stream("q\n");
    for (int i = 0; i < pdf.pageCount() && i < (int)pages.size(); i++) {
        if (pages[i].ops.empty()) continue;
        int number = pdf.pageObject(i);
        PdfObj page = pdf.object(number);
        auto copy = std::make_shared<PdfDict>(*page.dict);
        auto contents = std::make_shared<vector<PdfObj>>();
        contents->push_back(ref(before));
        const PdfObj& old = (*copy)["Contents"];
        PdfObj list = old.kind == PdfObj::Ref ? pdf.resolve(old) : old;
        if (list.kind == PdfObj::List) contents->insert(contents->end(), list.list->begin(), list.list->end()); else if (old.kind != PdfObj::Null) contents->push_back(old);
        contents->push_back(ref(stream("\nQ\n" + commands(pages[i]))));
        PdfObj c;
        c.kind = PdfObj::List;
        c.list = contents;
        (*copy)["Contents"] = c;
        PdfObj resources = pdf.inherited(i, "Resources");
        auto res = std::make_shared<PdfDict>(resources.dict ? *resources.dict : PdfDict());
        PdfObj font = res->count("Font") ? pdf.resolve((*res)["Font"]) : PdfObj();
        auto named = std::make_shared<PdfDict>(font.dict ? *font.dict : PdfDict());
        for (int k = 0; k < 3; k++) (*named)["A" + std::to_string(k)] = ref(fonts[k]);
        font.kind = resources.kind = PdfObj::Dict;
        font.dict = named;
        (*res)["Font"] = font;
        resources.dict = res;
        (*copy)["Resources"] = resources;
        page.dict = copy;
        object(number, written(page));
    }
    size_t table = out.size();
    out += "xref\n";
    for (auto& o : at) { char b[40]; snprintf(b, sizeof b, "%d 1\n%010u 00000 n \n", o.first, (unsigned)o.second); out += b; }
    PdfObj trailer = pdf.trailer;
    auto t = std::make_shared<PdfDict>();
    for (const char* k : { "Root", "Info", "ID" }) if (trailer.dict && trailer.dict->count(k)) (*t)[k] = (*trailer.dict)[k];
    PdfObj n;
    n.kind = PdfObj::Number;
    n.number = next;
    (*t)["Size"] = n;
    n.number = (double)pdf.lastXref();
    (*t)["Prev"] = n;
    trailer.kind = PdfObj::Dict;
    trailer.dict = t;
    return out + "trailer\n" + written(trailer) + "\nstartxref\n" + std::to_string(table) + "\n%%EOF\n";
}

} // namespace aoc
