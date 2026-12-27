// Writes the values on top of the eight-page form of 2015.
#include "draw.h"
#include "../core/check.h"
#include "../core/zip.h"
#include "../read/pdf.h"

#include <algorithm>
#include <cmath>

namespace aoc {

static const unsigned Ink = 0x0B2A6F;

/// Writes a value into a box, smaller or over several lines when it does not fit.
static void fillBox(Page& page, double x0, double y0, double x1, double y1, const string& value, bool cover) {
    if (value.empty()) return;
    if (cover) page.ops.push_back({ Op::Fill, x0 + 1.2, y0 + 1.2, x1 - 1.2, y1 - 1.2, 0, 0, 0xFFFFFF, "" });
    double w = x1 - x0 - 6, h = y1 - y0 - 2, size = 9;
    vector<string> lines;
    for (;; size -= 0.5) {
        lines = wrapText(value, w, size, false);
        if (lines.size() * size * 1.18 <= h || size <= 4.5) break;
        if (lines.size() == 1 && size * 0.95 <= h) break;
    }
    double step = size * 1.18, y = y0 + (y1 - y0 - lines.size() * step) / 2 + size * 0.93;
    for (const string& l : lines) { if (y - size > y1) break; page.ops.push_back({ Op::Text, x0 + 3, y, 0, 0, size, 0, Ink, l }); y += step; }
}

vector<Page> drawOldForm(const Filing& f) {
    vector<Page> pages(8);
    for (Page& p : pages) { p.width = 595.32; p.height = 841.92; }
    const Form& form = Form::get();
    for (string line : split(resource("old.txt"), '\n')) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (line.empty() || line[0] == '#') continue;
        vector<string> v = split(line, '|');
        v.resize(8);
        Page& page = pages.at((size_t)atoi(v[0].c_str()) - 1);
        double a[4];
        for (int i = 0; i < 4; i++) a[i] = atof(v[2 + i].c_str());
        const string& key = v[6];
        if (v[1] == "dot") {
            const Row* r = form.row(key);
            if (r && f.applies(*r) && lower(f.get(key)) == lower(v[7])) page.ops.push_back({ Op::Dot, a[0], a[1], 0, 0, 2.7, 0, Ink, "" });
            continue;
        }
        string value;
        if (key == "srn") value = f.srn;
        else if (key == "files") { for (const Row* r : form.section("files")->rows) if (!f.get(r->key).empty()) value += (value.empty() ? "" : "\n") + f.get(r->key); if (!value.empty()) { fillBox(page, a[0], a[1], a[2], std::min(a[3], a[1] + 14.0 * split(value, '\n').size() + 8), value, false); } continue; }
        else if (key.find('+') != string::npos) {
            optional<Dec> sum;
            for (const string& k : split(key, '+')) if (auto x = f.amount(k)) sum = sum.value_or(0) + *x;
            if (sum) value = num::raw(*sum);
        }
        else { const Row* r = form.find(key); if (r && f.applies(*r)) value = f.output(key); }
        fillBox(page, a[0], a[1], a[2], a[3], value, v[7] == "over");
    }
    size_t errors = 0;
    for (const Issue& i : check::run(f)) errors += i.error;
    for (Page& p : pages) {
        if (errors) p.ops.push_back({ Op::Text, 18, 16, 0, 0, 7, 1, 0xB00020, "DRAFT: " + std::to_string(errors) + (errors == 1 ? " point is" : " points are") + " still open" });
        p.ops.push_back({ Op::Text, 18, 833, 0, 0, 6.5, 0, 0x555555, "Copy for the file, made with AOC-4 Filler. This form of 2015 is no longer accepted by MCA for new filings." });
    }
    return pages;
}

string oldFormPdf(const Filing& f) { return writeOnPdf(resource("aoc4-2015.pdf"), drawOldForm(f)); }

} // namespace aoc
