// Reads a filed Form AOC-4: finds the boxes on every page and lines up their labels with the layout of the form.
#include "extract.h"
#include "../core/layout.h"

#include <algorithm>
#include <cmath>

namespace aoc {

bool isFiledForm(const vector<Line>& first) {
    string s;
    for (const Line& l : first) s += " " + normal(l.text());
    return has(s, "form no aoc 4") && (has(s, "filing financial statement") || has(s, "137 of the companies act"));
}

namespace {

struct Cage {
    double x0, y0, x1, y1;
    vector<const PdfWord*> words;
    vector<int> inner;
    int outer = -1;
    bool holds(double x, double y) const { return x > x0 - 1 && x < x1 + 1 && y > y0 - 1 && y < y1 + 1; }
};

string textOf(vector<const PdfWord*> words) {
    std::stable_sort(words.begin(), words.end(), [](const PdfWord* a, const PdfWord* b) { return std::fabs(a->base - b->base) > 2 ? a->base < b->base : a->left < b->left; });
    string s;
    for (const PdfWord* w : words) s += (s.empty() ? "" : " ") + w->text;
    return s;
}

/// Closed boxes made of four thin lines
vector<Cage> boxesOf(const PdfPage& page) {
    vector<PdfRect> h, v;
    for (const PdfRect& r : page.lines) (r.x1 - r.x0 >= r.y1 - r.y0 ? h : v).push_back(r);
    std::sort(h.begin(), h.end(), [](const PdfRect& a, const PdfRect& b) { return a.y0 < b.y0; });
    vector<Cage> out;
    for (size_t i = 0; i < h.size(); i++) {
        double x0 = h[i].x0, x1 = h[i].x1, y0 = h[i].y0;
        if (x1 - x0 < 8) continue;
        for (size_t j = i + 1; j < h.size(); j++) {
            double y1 = h[j].y0;
            if (y1 - y0 < 6 || std::fabs(h[j].x0 - x0) > 1.2 || std::fabs(h[j].x1 - x1) > 1.2) continue;
            bool left = false, right = false;
            for (const PdfRect& s : v) {
                if (s.y0 > y0 + 1.5 || s.y1 < y1 - 1.5) continue;
                left |= std::fabs(s.x0 - x0) < 1.5;
                right |= std::fabs(s.x0 - x1) < 1.5;
            }
            if (!left || !right) continue;
            bool known = false;
            for (const Cage& b : out) if (std::fabs(b.x0 - x0) < 1.5 && std::fabs(b.x1 - x1) < 1.5 && std::fabs(b.y0 - y0) < 1.5 && std::fabs(b.y1 - y1) < 1.5) known = true;
            if (!known && !(x1 - x0 > page.width * 0.9 && y1 - y0 > page.height * 0.8)) out.push_back({ x0, y0, x1, y1, {}, {}, -1 });
            break;
        }
    }
    for (size_t i = 0; i < out.size(); i++) {
        double best = 1e18;
        for (size_t j = 0; j < out.size(); j++) {
            const Cage &a = out[i], &b = out[j];
            double area = (b.x1 - b.x0) * (b.y1 - b.y0);
            if (i == j || a.x0 < b.x0 - 1 || a.x1 > b.x1 + 1 || a.y0 < b.y0 - 1 || a.y1 > b.y1 + 1 || area <= (a.x1 - a.x0) * (a.y1 - a.y0) * 1.02 || area >= best) continue;
            best = area;
            out[i].outer = (int)j;
        }
    }
    // The frame of a whole table is not a cell.
    for (size_t i = 0; i < out.size(); i++) if (out[i].outer >= 0) out[out[i].outer].inner.push_back((int)i);
    return out;
}

struct Spot {
    enum Kind { Value, Choice, Row } kind;
    int page;
    double y, x;
    string label;
    vector<string> cells;    // cells of a row behind its label, or the value of a box
    vector<string> all;      // every cell of a row
    vector<string> inner;    // boxes inside the cells of a row
    string chosen;           // the option with the dot
    std::set<string> words;
};

std::set<string> wordSet(const string& s) {
    std::set<string> r;
    for (const string& w : split(normal(s), ' ')) if (!w.empty() && w != "the" && w != "of" && w != "and" && w != "dd" && w != "mm" && w != "yyyy") r.insert(w);
    return r;
}

/// How well a label from the file fits a label of the form.
double fit(const std::set<string>& file, const std::set<string>& form) {
    if (form.empty()) return file.empty() ? 0.5 : 0;
    int both = 0;
    for (const string& w : form) both += (int)file.count(w);
    if (!both) return 0;
    double cover = (double)both / form.size(), extra = (double)both / file.size();
    return cover * std::pow(extra, 0.3);
}

void pageItems(const PdfPage& page, int number, vector<Spot>& items) {
    vector<Cage> boxes = boxesOf(page);
    vector<const PdfWord*> loose;
    for (const PdfWord& w : page.words) {
        double x = (w.left + w.right) / 2, y = w.base - w.size * 0.3, best = 1e18;
        int in = -1;
        for (size_t i = 0; i < boxes.size(); i++) { double area = (boxes[i].x1 - boxes[i].x0) * (boxes[i].y1 - boxes[i].y0); if (boxes[i].holds(x, y) && area < best) { best = area; in = (int)i; } }
        // The frame around a table does not own the words between its cells.
        if (in >= 0 && boxes[in].inner.size() > 3) in = -1;
        if (in >= 0) boxes[in].words.push_back(&w); else loose.push_back(&w);
    }
    auto isChoice = [&](const PdfWord& w) {
        for (const PdfRect& d : page.dots) { double x = (d.x0 + d.x1) / 2, y = (d.y0 + d.y1) / 2; if (w.left > x && w.left - x < 16 && std::fabs(w.base - w.size * 0.3 - y) < 6) return true; }
        return false;
    };
    auto choicesIn = [&](vector<const PdfWord*>& words, vector<Spot>& to) {
        // Yes and No on one line, or the words next to a dot
        std::map<int, vector<const PdfWord*>> rows;
        for (const PdfWord* w : words) { bool put = false; for (auto& r : rows) if (std::abs(r.first - (int)(w->base * 10)) < 30) { r.second.push_back(w); put = true; break; } if (!put) rows[(int)(w->base * 10)].push_back(w); }
        for (auto& r : rows) {
            auto& row = r.second;
            std::sort(row.begin(), row.end(), [](const PdfWord* a, const PdfWord* b) { return a->left < b->left; });
            const PdfWord *yes = nullptr, *no = nullptr, *na = nullptr, *dot = nullptr;
            for (size_t i = 0; i < row.size(); i++) {
                if (row[i]->text == "Yes") yes = row[i];
                if (row[i]->text == "No" && yes) no = row[i];
                if (row[i]->text == "Not" && i + 1 < row.size() && row[i + 1]->text == "Applicable" && no) na = row[i];
                if (isChoice(*row[i])) dot = row[i];
                if (row[i]->text == "Individual" && i + 1 < row.size() && starts(row[i + 1]->text, "Auditor")) { yes = row[i]; no = row[i + 1]; }
            }
            bool pair = yes && no && no->left - yes->right > 15;
            if (!pair && !dot) continue;
            Spot it{ Spot::Choice, number, row[0]->base, row[0]->left, "", {}, {}, {}, "", {} };
            const PdfWord* first = pair ? yes : dot;
            it.y = first->base - 6;
            if (dot) {
                // Words that follow closely belong to the option.
                size_t i = std::find(row.begin(), row.end(), dot) - row.begin();
                it.chosen = dot->text;
                for (size_t k = i + 1; k < row.size() && row[k]->left - row[k - 1]->right < 6; k++) it.chosen += " " + row[k]->text;
            }
            vector<const PdfWord*> used;
            for (const PdfWord* w : row) if (w->left >= first->left - 1) used.push_back(w);
            it.cells = { na ? "3" : "2" };
            it.label = first->left < 200 ? "\x01" : ""; // options stand under their label
            words.erase(std::remove_if(words.begin(), words.end(), [&](const PdfWord* w) { return std::find(used.begin(), used.end(), w) != used.end(); }), words.end());
            to.push_back(it);
        }
    };

    vector<Spot> here;
    vector<std::pair<double, double>> span; // top and bottom of every item
    vector<double> leftOf, before;          // where its box starts, and where the box in front of it ends
    // Rows of cells
    vector<bool> used(boxes.size(), false);
    vector<int> order;
    for (size_t i = 0; i < boxes.size(); i++) if (boxes[i].inner.size() <= 3 || boxes[i].words.size() > 0) order.push_back((int)i);
    std::sort(order.begin(), order.end(), [&](int a, int b) { return std::fabs(boxes[a].y0 - boxes[b].y0) > 1 ? boxes[a].y0 < boxes[b].y0 : boxes[a].x0 < boxes[b].x0; });
    for (int i : order) {
        if (used[i]) continue;
        vector<int> row = { i };
        for (int j : order) if (j != i && !used[j] && std::fabs(boxes[j].y0 - boxes[i].y0) < 3 && std::fabs(boxes[j].y1 - boxes[i].y1) < 5 && std::fabs(boxes[j].x0 - boxes[row.back()].x1) < 4) row.push_back(j);
        if (row.size() < 2) continue;
        Spot it{ Spot::Row, number, boxes[i].y0, boxes[i].x0, "", {}, {}, {}, "", {} };
        for (int k : row) {
            used[k] = true;
            vector<Spot> options;
            choicesIn(boxes[k].words, options);
            if (!options.empty()) it.chosen = options[0].chosen.empty() ? "?" : options[0].chosen;
            it.cells.push_back(textOf(boxes[k].words));
            vector<int> in = boxes[k].inner;
            std::sort(in.begin(), in.end(), [&](int a, int b) { return boxes[a].y0 < boxes[b].y0; });
            for (int q : in) { used[q] = true; it.inner.push_back(textOf(boxes[q].words)); }
        }
        here.push_back(it);
        span.push_back({ boxes[i].y0, boxes[i].y1 });
        leftOf.push_back(0);
        before.push_back(0);
    }
    for (int i : order) {
        if (used[i]) continue;
        used[i] = true;
        Spot it{ Spot::Value, number, boxes[i].y0, boxes[i].x0, "", { textOf(boxes[i].words) }, {}, {}, "", {} };
        double prev = 0;
        for (size_t k = 0; k < boxes.size(); k++) if ((int)k != i && boxes[k].x1 < boxes[i].x0 && boxes[k].y0 < boxes[i].y1 && boxes[k].y1 > boxes[i].y0 && boxes[k].x1 - boxes[k].x0 < 250) prev = std::max(prev, boxes[k].x1);
        here.push_back(it);
        span.push_back({ boxes[i].y0, boxes[i].y1 });
        leftOf.push_back(boxes[i].x0);
        before.push_back(prev);
    }
    size_t boxed = here.size();
    choicesIn(loose, here);
    for (size_t i = boxed; i < here.size(); i++) { span.push_back({ here[i].y - 2, here[i].y + 8 }); leftOf.push_back(1e9); before.push_back(0); }

    // Every loose line of text belongs to one box or one group of options.
    std::sort(loose.begin(), loose.end(), [](const PdfWord* a, const PdfWord* b) { return std::fabs(a->base - b->base) > 2 ? a->base < b->base : a->left < b->left; });
    vector<vector<const PdfWord*>> lines;
    for (const PdfWord* w : loose) { if (!lines.empty() && std::fabs(lines.back()[0]->base - w->base) <= 2) lines.back().push_back(w); else lines.push_back({ w }); }
    int last = -1;
    double lastBase = -100;
    vector<vector<const PdfWord*>> labels(here.size());
    for (auto& l : lines) {
        double y = l[0]->base;
        bool any = false;
        for (const PdfWord* w : l) {
            int to = -1;
            double best = 1e9;
            for (size_t i = 0; i < here.size(); i++) {
                if (here[i].kind == Spot::Row || starts(here[i].label, "\x01") || y < span[i].first - 4 || y > span[i].second + 4) continue;
                double x = w->left;
                double far = x >= before[i] && x < leftOf[i] ? leftOf[i] - x : 5000 + std::fabs(x - leftOf[i]);
                far += std::fabs(y - span[i].first - 8) * 0.01;
                if (far < best) { best = far; to = (int)i; }
            }
            if (to >= 0) { labels[to].push_back(w); last = to; lastBase = y; any = true; }
        }
        if (any) continue;
        // Text above options that stand on a line of their own
        int next = -1;
        for (size_t i = 0; i < here.size(); i++) if (starts(here[i].label, "\x01") && span[i].first > y - 3 && span[i].first - y < 40 && (next < 0 || span[i].first < span[next].first)) next = (int)i;
        bool follows = last >= 0 && y - lastBase < 13 && last != next;
        if (next >= 0 && !follows) { for (const PdfWord* w : l) labels[next].push_back(w); last = next; lastBase = y; continue; }
        if (follows) { for (const PdfWord* w : l) labels[last].push_back(w); lastBase = y; }
        else last = -1;
    }
    for (size_t i = 0; i < here.size(); i++) if (here[i].kind != Spot::Row) here[i].label = textOf(labels[i]);
    std::stable_sort(here.begin(), here.end(), [](const Spot& a, const Spot& b) { return std::fabs(a.y - b.y) > 1.5 ? a.y < b.y : a.x < b.x; });
    items.insert(items.end(), here.begin(), here.end());
}

/// A place in the form that an item can be lined up with
struct Goal { const Piece* piece; string key; Spot::Kind kind; std::set<string> words; };

} // namespace

FoundSet readFiledForm(PdfFile& pdf, const string& source) {
    FoundSet set;
    set.source = source;
    set.filed = true;
    set.kind = "Filed Form AOC-4";
    vector<Spot> items;
    for (int i = 0; i < pdf.pageCount(); i++) pageItems(pdf.page(i), i + 1, items);

    vector<Goal> goals;
    const Form& form = Form::get();
    for (const Piece& p : formLayout()) {
        string all = p.label + " " + p.small;
        switch (p.kind) {
        case Piece::Box: case Piece::Wide: goals.push_back({ &p, p.key, Spot::Value, wordSet(all) }); break;
        case Piece::Pair: goals.push_back({ &p, p.key, Spot::Value, wordSet(p.label) }); goals.push_back({ &p, p.key2, Spot::Value, wordSet(p.label2) }); break;
        case Piece::Declare: goals.push_back({ &p, p.key, Spot::Value, wordSet("I am authorised by the Board of Directors of the Company vide resolution number") }); goals.push_back({ &p, p.key2, Spot::Value, wordSet("dated to sign this form and declare that all the requirements of Companies Act, 2013 and the rules") }); break;
        case Piece::YesNo: case Piece::YesNoNa: case Piece::Pick: goals.push_back({ &p, p.key, Spot::Choice, wordSet(all) }); break;
        case Piece::YearRow: case Piece::SingleRow: case Piece::MatrixRow: if (!p.key.empty()) goals.push_back({ &p, p.key, Spot::Row, wordSet(p.label) }); break;
        case Piece::Grid: goals.push_back({ &p, p.key, Spot::Row, wordSet(join(p.heads, " ")) }); break;
        default: break;
        }
    }
    for (Spot& it : items) {
        if (it.kind == Spot::Row) {
            it.all = it.cells;
            for (size_t i = 0; i < it.cells.size() && i < 2; i++) if (std::count_if(it.cells[i].begin(), it.cells[i].end(), isAlpha) >= 3 && it.cells[i].find_first_not_of("()IVX ") != string::npos) { it.label = it.cells[i]; it.cells.erase(it.cells.begin(), it.cells.begin() + (long)i + 1); break; }
            it.words = wordSet(it.label);
        } else it.words = wordSet(it.label);
    }
    size_t n = items.size(), m = goals.size();
    vector<vector<float>> score(n, vector<float>(m, 0));
    vector<std::set<string>> whole(n);
    for (size_t i = 0; i < n; i++) if (items[i].kind == Spot::Row) whole[i] = wordSet(items[i].label + " " + join(items[i].cells, " "));
    for (size_t i = 0; i < n; i++) for (size_t j = 0; j < m; j++) {
        if (items[i].kind != goals[j].kind) continue;
        const Piece& p = *goals[j].piece;
        double s;
        if (p.kind == Piece::Grid) s = items[i].cells.size() + 1 == p.heads.size() || items[i].cells.size() == p.heads.size() ? fit(whole[i], goals[j].words) : 0;
        else if (items[i].kind == Spot::Row) {
            size_t values = items[i].cells.size();
            if (p.kind == Piece::YearRow ? values < 2 || values > 3 : p.kind == Piece::MatrixRow ? values < 3 || values > 4 : values > 2) continue;
            s = fit(items[i].words, goals[j].words);
        } else s = fit(items[i].words, goals[j].words);
        score[i][j] = s >= 0.55 ? (float)s : 0;
    }
    vector<vector<float>> best(n + 1, vector<float>(m + 1, 0));
    for (size_t i = n; i-- > 0;) for (size_t j = m; j-- > 0;) {
        float v = std::max(best[i + 1][j], best[i][j + 1]);
        if (score[i][j] > 0) v = std::max(v, best[i + 1][j + 1] + score[i][j]);
        best[i][j] = v;
    }

    int masked = 0;
    std::map<string, string> stated;
    auto put = [&](const string& key, string value, int page) {
        const Col* col = nullptr;
        const Row* row = form.find(key, &col);
        value = trim(value);
        if (!row || value.empty()) return;
        if (value.find('*') != string::npos) { masked++; return; }
        if (key == "co.email") value = replaceAll(value, " ", ""); // broken over two lines
        const string& type = col->type;
        if (col->number()) { auto v = num::parse(value); if (!v) return; value = num::raw(*v); }
        else if (type == "date") { auto d = dates::parse(value); if (!d) return; value = dates::show(*d); }
        else if (type == "opt" || type == "yn" || type == "yna") {
            vector<string> options = type == "opt" ? row->options : type == "yn" ? vector<string>{ "Yes", "No" } : vector<string>{ "Yes", "No", "Not applicable" };
            string fits;
            double top = 0.6;
            for (const string& o : options) { double s = lower(o) == lower(value) ? 2 : alike(normal(o), normal(value)); if (s > top) { top = s; fits = o; } }
            if (fits.empty()) return;
            value = fits;
        }
        if (row->isTotal()) { stated[key] = value; return; }
        if (col->suffix == "why" && (value == "0" || value == "-")) return;
        set.facts.push_back({ key, value, "page " + std::to_string(page), "", false, true });
    };

    vector<int> match(n, -1);
    for (size_t i = 0, j = 0; i < n && j < m;) {
        if (score[i][j] > 0 && std::fabs(best[i][j] - (best[i + 1][j + 1] + score[i][j])) < 1e-3) { match[i] = (int)j; i++; j++; }
        else if (best[i + 1][j] >= best[i][j + 1]) i++;
        else j++;
    }
    string signer, srn, filed;
    for (size_t i = 0; i < n; i++) {
        const Spot& it = items[i];
        if (it.kind == Spot::Row && it.inner.size() >= 4 && dates::parse(it.inner[2]) && dates::parse(it.inner[3])) { put("fy.pfrom", it.inner[2], it.page); put("fy.pto", it.inner[3], it.page); }
        if (it.kind == Spot::Value && match[i] < 0) {
            string l = normal(it.label);
            if (has(l, "service request number")) srn = it.cells[0];
            if (has(l, "eform filing date")) filed = it.cells[0];
        }
        if (it.kind == Spot::Choice && !it.chosen.empty() && match[i] < 0) {
            string c = normal(it.chosen);
            if (has(c, "whole time practice")) put("dec.pro", ends(c, " or") ? it.chosen.substr(0, it.chosen.size() - 3) : it.chosen, it.page);
            if (c == "associate" || c == "fellow") put("dec.pro_type", it.chosen, it.page);
        }
        if (match[i] < 0) continue;
        const Goal& g = goals[match[i]];
        const Piece& p = *g.piece;
        if (p.kind == Piece::Grid) {
            for (size_t k = i + 1, line = 1; k < n && match[k] < 0 && items[k].kind == Spot::Row && line <= 9; k++) {
                const vector<string>& cells = items[k].all;
                const Row* row = form.row(p.key + "." + std::to_string(line));
                if (!row || cells.size() != p.heads.size()) continue;
                size_t skip = p.key == "cag" ? 1 : 0;
                bool any = false;
                for (size_t c = skip; c < cells.size() && c - skip < row->cols.size(); c++) if (!trim(cells[c]).empty()) { any = true; put(row->cellKey(row->cols[c - skip]), cells[c], it.page); }
                if (any) line++;
            }
            continue;
        }
        if (it.kind == Spot::Choice) { put(g.key, it.chosen, it.page); continue; }
        if (it.kind == Spot::Value) {
            if (g.key.empty()) { if (p.bold && signer.empty()) signer = it.cells[0]; continue; }
            put(g.key, it.cells[0], it.page);
            continue;
        }
        const Row* row = form.row(g.key);
        if (p.kind == Piece::SingleRow) {
            if (!it.chosen.empty()) { put(g.key, it.chosen, it.page); continue; }
            if (!it.inner.empty()) { put(g.key, it.inner[0], it.page); continue; }
            if (!it.cells.empty()) put(g.key, it.cells[0], it.page);
            if (it.cells.size() > 1 && !p.key2.empty()) put(p.key2, it.cells[1], it.page);
            continue;
        }
        for (size_t c = 0; c < it.cells.size() && c < row->cols.size(); c++) put(row->cellKey(row->cols[c]), it.cells[c], it.page);
        if (p.kind == Piece::MatrixRow && !p.key2.empty() && !it.inner.empty() && it.inner[0] != "0") put(p.key2, it.inner[0], it.page);
    }
    // The number of the signer is masked in its own box but printed in the signature.
    bool known = false;
    for (const Fact& f : set.facts) known |= f.key == "dec.id";
    if (!known) for (const string& w : split(signer, ' ')) if (w.size() == 8 && std::all_of(w.begin(), w.end(), isDigit)) { put("dec.id", w, 0); break; }

    // The totals printed on the form prove that everything was read.
    Filing f;
    for (const Fact& x : set.facts) f.set(x.key, x.value);
    int wrong = 0, right = 0;
    for (auto& s : stated) if (f.amount(s.first)) { if (*f.amount(s.first) == *num::parse(s.second)) right++; else { wrong++; if (wrong <= 5) set.notes.push_back(form.labelOf(s.first) + ": the form shows " + num::show(*num::parse(s.second)) + ", but the figures read add up to " + num::show(*f.amount(s.first)) + "."); } }
    set.agrees = right > 0 && wrong == 0;
    set.to = f.date("fy.to");
    int figures = 0;
    for (const Fact& x : set.facts) { const Col* c = nullptr; form.find(x.key, &c); if (c && c->number()) figures++; }
    if (set.facts.empty()) throw Fail("This is an empty AOC-4 form. It has no figures to import.");
    if (figures < 5) set.notes.push_back("Few figures were found in this form. It may be an older layout.");
    if (!srn.empty()) set.notes.push_back("Filed with SRN " + srn + (filed.empty() ? "" : " on " + filed) + ".");
    if (masked) set.notes.push_back("MCA hides part of e-mail addresses and numbers with *. Enter those by hand.");
    return set;
}

} // namespace aoc
