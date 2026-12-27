#include "extract.h"

#include <algorithm>

namespace aoc {

static bool picture(const string& e) { return e == ".jpg" || e == ".jpeg" || e == ".png" || e == ".bmp" || e == ".tif" || e == ".tiff"; }

/// Puts what a scan gave behind what the text gave.
static void merge(FoundSet& set, FoundSet scan) {
    vector<FoundSet> both;
    both.push_back(std::move(set));
    both.push_back(std::move(scan));
    withoutRepeats(both);
    FoundSet &a = both[0], &b = both[1];
    a.rows.insert(a.rows.end(), b.rows.begin(), b.rows.end());
    for (Fact& f : b.facts) { bool twice = false; for (const Fact& g : a.facts) twice |= g.key == f.key; if (!twice) a.facts.push_back(f); }
    if (a.unit == 1) a.unit = b.unit;
    if (!a.to) a.to = b.to;
    if (a.kind.empty()) a.kind = b.kind;
    for (const string& n : b.notes) if (std::find(a.notes.begin(), a.notes.end(), n) == a.notes.end()) a.notes.push_back(n);
    set = std::move(a);
}

FoundSet readAccounts(const string& path, const ScanPage& scan) {
    string name = baseName(path), ext = extension(path);
    auto scanPages = [&](const vector<int>& pages) {
        vector<Line> lines;
        int lost = 0;
        for (int p : pages) { vector<Line> l = linesOf(scan(path, p), p); lost += dropUnsure(l); lines.insert(lines.end(), l.begin(), l.end()); }
        FoundSet s = fromLines(lines, name, true);
        if (lost) s.notes.push_back(std::to_string(lost) + (lost == 1 ? " figure" : " figures") + " could not be read for certain and must be typed in.");
        return s;
    };
    if (picture(ext)) {
        if (!scan) throw Fail("Pictures can only be read on Windows 10 or 11.");
        return scanPages({ 1 });
    }
    string bytes = readFile(path);
    if (PdfFile::looksLike(bytes)) {
        PdfFile pdf(std::move(bytes));
        vector<Line> lines;
        vector<int> pictures;
        for (int i = 0; i < pdf.pageCount(); i++) {
            PdfPage p = pdf.page(i);
            if (p.scanned()) { if (p.images > 0.3) pictures.push_back(i + 1); continue; }
            vector<Line> l = linesOf(p, i + 1);
            if (i == 0 && isFiledForm(l)) return readFiledForm(pdf, name);
            lines.insert(lines.end(), l.begin(), l.end());
        }
        FoundSet set = fromLines(lines, name, false);
        if (!pictures.empty()) {
            if (scan) merge(set, scanPages(pictures));
            else set.notes.push_back(std::to_string(pictures.size()) + (pictures.size() == 1 ? " page is a scan" : " pages are scans") + " that this version of Windows cannot read. Type those figures in, or use Windows 10 or 11.");
        }
        return set;
    }
    if (starts(bytes, "PK\x03\x04") || isOldOffice(bytes)) return fromLines(linesOf(Book::read(bytes, name)), name, false);
    return readCopied(bytes, name);
}

FoundSet readCopied(const string& bytes, const string& name) {
    string text = decodeText(bytes);
    if (isTally(text)) return readTally(text, name);
    return fromLines(linesOf(Book::read(bytes, name)), name, false);
}

} // namespace aoc
