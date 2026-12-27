#include "layout.h"

#include <cstdlib>

namespace aoc {

static void label(Piece& p, string s) {
    while (!s.empty() && s[0] == ' ') { s.erase(0, 1); p.indent++; }
    if (!s.empty() && s[0] == '!') { p.bold = true; s.erase(0, 1); }
    size_t c = s.find('^');
    if (c != string::npos) { p.small = s.substr(c + 1); s.resize(c); }
    p.label = s;
}

static vector<Piece> parseLayout(const string& text) {
    static const std::map<string, Piece::Kind> kinds = {
        { "rule", Piece::Rule }, { "seg", Piece::Seg }, { "p", Piece::Text }, { "box", Piece::Box }, { "wide", Piece::Wide }, { "yn", Piece::YesNo }, { "yna", Piece::YesNoNa }, { "pick", Piece::Pick }, { "list", Piece::List }, { "pair", Piece::Pair },
        { "grid", Piece::Grid }, { "year", Piece::Year }, { "y", Piece::YearRow }, { "single", Piece::Single }, { "v", Piece::SingleRow }, { "matrix", Piece::Matrix }, { "m", Piece::MatrixRow }, { "end", Piece::End }, { "declare", Piece::Declare }
    };
    vector<Piece> r;
    for (string line : split(text, '\n')) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (line.empty() || line[0] == '#') continue;
        vector<string> f = split(line, '|');
        f.resize(8);
        auto k = kinds.find(f[0]);
        if (k == kinds.end()) throw Fail("Bad line in the layout: " + line);
        Piece p;
        p.kind = k->second;
        auto widths = [&](const string& s) { for (const string& w : split(s, ',')) p.widths.push_back(atof(w.c_str())); };
        switch (p.kind) {
        case Piece::Seg: label(p, f[1]); p.bold = true; break;
        case Piece::Text: label(p, f[1]); break;
        case Piece::Box: case Piece::Wide: case Piece::YesNo: case Piece::YesNoNa: p.key = f[1]; label(p, f[2]); break;
        case Piece::Pick: case Piece::List: p.key = f[1]; label(p, f[2]); p.options = split(f[3], '/'); break;
        case Piece::Pair: p.key = f[1]; label(p, f[2]); p.key2 = f[3]; p.label2 = f[4]; break;
        case Piece::Grid: p.key = f[1]; p.heads = split(f[2], '>'); widths(f[3]); break;
        case Piece::Year: p.numbered = f[1] == "numbered"; p.mode = f[2]; p.heads = { f[3], f[4] }; break;
        case Piece::YearRow: p.no = f[1]; label(p, f[2]); p.key = f[3]; break;
        case Piece::SingleRow: p.no = f[1]; label(p, f[2]); p.key = f[3]; p.key2 = f[4]; break;
        case Piece::Matrix: p.heads = split(f[1], '>'); widths(f[2]); break;
        case Piece::MatrixRow: label(p, f[1]); p.key = f[2]; p.key2 = f[3]; break;
        case Piece::Declare: p.key = "dec.res_no"; p.key2 = "dec.res_date"; break;
        default: break;
        }
        if (p.kind == Piece::YesNo) p.options = { "Yes", "No" };
        if (p.kind == Piece::YesNoNa) p.options = { "Yes", "No", "Not Applicable" };
        r.push_back(std::move(p));
    }
    return r;
}

const vector<Piece>& formLayout() {
    static const vector<Piece> layout = parseLayout(resource("v3.txt"));
    return layout;
}

} // namespace aoc
