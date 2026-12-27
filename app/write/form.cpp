// Draws the filled form in the layout that the MCA website prints.
#include "draw.h"
#include "../core/check.h"
#include "../core/layout.h"

#include <algorithm>

namespace aoc {

namespace {

const double Left = 32, Right = 580, Top = 30, Bottom = 760, Body = 8.6, Small = 6.8, Step = 10.6;

struct Drawer {
    const Filing& f;
    vector<Page> pages;
    double y = Top;

    explicit Drawer(const Filing& filing) : f(filing) { newPage(); }

    void newPage() { pages.emplace_back(); y = Top; box(18, 18, 594, 774, 1); }
    void need(double h) { if (y + h > Bottom) newPage(); }

    void add(Op o) { pages.back().ops.push_back(std::move(o)); }
    void text(double x, double base, const string& s, double size = Body, int style = 0) { if (!s.empty()) add({ Op::Text, x, base, 0, 0, size, style, 0, s }); }
    void line(double x, double y0, double x2, double y2, double w = 0.75) { add({ Op::Line, x, y0, x2, y2, w, 0, 0, "" }); }
    void box(double x, double y0, double x2, double y2, double w = 0.75) { add({ Op::Rect, x, y0, x2, y2, w, 0, 0, "" }); }

    /// Several lines of text from y0 down. Returns where they end.
    double block(double x, double y0, double width, const string& s, double size = Body, int style = 0, bool center = false) {
        if (s.empty()) return y0;
        double step = size * 1.23;
        for (const string& l : wrapText(s, width, size, style == 1)) {
            text(center ? x + (width - textWidth(l, size, style == 1)) / 2 : x, y0 + size, l, size, style);
            y0 += step;
        }
        return y0;
    }
    static double high(const string& s, double width, double size = Body, bool bold = false) { return s.empty() ? 0 : wrapText(s, width, size, bold).size() * size * 1.23; }

    void radio(double x, double base, const string& word, bool on) {
        add({ Op::Ring, x + 5, base - 3, 0, 0, 5, 0, 0, "" });
        if (on) add({ Op::Dot, x + 5, base - 3, 0, 0, 2.2, 0, 0, "" });
        text(x + 13, base, word);
    }

    string shown(const string& key) const {
        const Col* c = nullptr;
        const Row* r = Form::get().find(key, &c);
        return !r || !f.applies(*r) ? "" : f.output(key);
    }

    /// A box with its value. Long values make the box taller.
    static double boxHeight(const string& value, double width) { return std::max(24.0, high(value, width - 8) + 7); }
    void valueBox(double x, double y0, double width, double height, const string& value) {
        box(x, y0, x + width, y0 + height, 0.9);
        double h = high(value, width - 8);
        block(x + 4, y0 + (height - h) / 2, width - 8, value);
    }

    void labelled(const Piece& p, double boxX, double boxW, const string& value) {
        double x = Left + p.indent * 4.5, w = boxX - 20 - x;
        double lh = high(p.label, w, Body, p.bold) + (p.small.empty() ? 0 : high(p.small, w - 8, Small) + 3), bh = boxHeight(value, boxW);
        need(std::max(lh, bh) + 14);
        double e = block(x, y - 1, w, p.label, Body, p.bold);
        if (!p.small.empty()) block(x + 8, e + 2, w - 8, p.small, Small, 2);
        valueBox(boxX, y, boxW, bh, value);
        y += std::max(lh, bh) + 14;
    }

    void choices(const Piece& p) {
        string value = shown(p.key);
        double x = Left + p.indent * 4.5, w = 372;
        auto on = [&](const string& o) { return !value.empty() && normal(o) == normal(value); };
        if (p.kind == Piece::YesNoNa || p.options.size() > 2) {
            double lh = high(p.label, Right - x);
            need(lh + 32);
            double e = block(x, y - 1, Right - x, p.label);
            double at[] = { Left + 22, 206, 372 };
            for (size_t i = 0; i < p.options.size() && i < 3; i++) radio(at[i], e + 16, p.options[i], on(p.options[i]));
            y = e + 30;
            return;
        }
        double lh = high(p.label, w - (x - Left));
        need(std::max(lh, 12.0) + 14);
        block(x, y - 1, w - (x - Left), p.label);
        radio(427, y + 8, p.options[0], on(p.options[0]));
        radio(495, y + 8, p.options[1], on(p.options[1]));
        y += std::max(lh, 12.0) + 14;
    }

    // ---- Tables

    struct CellText { string text; bool bold = false, center = true; double indent = 0, size = Body; };
    void row(const vector<double>& x, const vector<CellText>& cells, double least = 18) {
        double h = least;
        for (size_t i = 0; i < cells.size(); i++) h = std::max(h, high(cells[i].text, x[i + 1] - x[i] - 6 - cells[i].indent, cells[i].size, cells[i].bold) + 7);
        if (y + h > Bottom) { newPage(); }
        for (size_t i = 0; i < cells.size(); i++) {
            box(x[i], y, x[i + 1], y + h);
            double w = x[i + 1] - x[i] - 6 - cells[i].indent, t = high(cells[i].text, w, cells[i].size, cells[i].bold);
            block(x[i] + 3 + cells[i].indent, y + (h - t) / 2, w, cells[i].text, cells[i].size, cells[i].bold, cells[i].center);
        }
        y += h;
    }

    static string short_(const optional<Date>& d) { return d ? dates::show(*d) : ""; }

    /// The heading of a table with two years. The days stand in small boxes under the words.
    void yearHead(const Piece& p, const vector<double>& x) {
        optional<Date> from = f.date("fy.from"), to = f.date("fy.to"), pf = f.date("fy.pfrom"), pt = f.date("fy.pto");
        if (!pt && from) pt = dates::addDays(*from, -1);
        if (!pf && pt) pf = dates::addDays(dates::addMonths(dates::addDays(*pt, 1), -12), 0);
        size_t first = p.numbered ? 2 : 1;
        if (p.mode.empty()) {
            vector<CellText> head;
            if (p.numbered) head.push_back({ "" });
            head.push_back({ "Particulars", true, true });
            for (const string& h : p.heads) head.push_back({ h, true, true });
            head.push_back({ "Reason for change in pre-filled figures of previous reporting period", true, true });
            need(80);
            row(x, head);
            return;
        }
        bool period = p.mode == "period";
        double h = period ? 152 : 112;
        need(h + 40);
        for (size_t i = 0; i + 1 < x.size(); i++) box(x[i], y, x[i + 1], y + h);
        block(x[first - 1] + 3, y + 5, x[first] - x[first - 1] - 6, "Particulars", Body, 1);
        if (p.numbered) block(x[first + 2] + 3, y + 5, x[first + 3] - x[first + 2] - 6, "Reason for change in pre-filled figures of previous reporting period", Body, 1);
        for (size_t i = 0; i < 2; i++) {
            double a = x[first + i], w = x[first + i + 1] - a;
            block(a + 4, y + 5, w - 8, p.heads[i], Body, 1);
            vector<std::pair<string, string>> days;
            if (period) days = { { "From", short_(i ? pf : from) }, { "To", short_(i ? pt : to) } };
            else days = { { "", short_(i ? pt : to) } };
            double at = y + (period ? 62 : 66);
            for (auto& d : days) {
                if (!d.first.empty()) { text(a + 5, at + 8, d.first, Body, 1); at += 13; }
                box(a + 5, at, a + w - 5, at + 16);
                text(a + 9, at + 11, d.second);
                at += 18;
                if (!period) text(a + 5, at + 9, "(DD/MM/YYYY)", Body, 1);
                at += 13;
            }
        }
        y += h;
    }

    void tableRow(const Piece& p, const vector<double>& x, bool numbered) {
        vector<CellText> cells;
        if (numbered) cells.push_back({ p.no, true, true, -2, 7.6 });
        cells.push_back({ p.label, p.bold, false, p.indent * 4.5 });
        const Row* r = p.key.empty() ? nullptr : Form::get().row(p.key);
        auto value = [&](const char* suffix) { return r ? shown(p.key + suffix) : string(); };
        cells.push_back({ value(".cy") });
        cells.push_back({ value(".py") });
        {
            bool why = false;
            if (r) for (const Col& c : r->cols) why |= c.suffix == "why";
            cells.push_back({ why ? value(".why") : "" });
        }
        row(x, cells);
    }

    void singleRow(const Piece& p, const vector<double>& x) {
        const Row* r = p.key.empty() ? nullptr : Form::get().row(p.key);
        double w = x[2] - x[1] - 6 - p.indent * 4.5;
        bool yesNo = r && r->type == "yn";
        double lh = high(p.label, w, Body, p.bold), h = std::max(yesNo ? 24.0 : 20.0, lh + 8);
        if (y + h > Bottom) newPage();
        // The amount and, behind it, the percentage
        double split = p.key2.empty() ? x[3] : x[2] + (x[3] - x[2]) * 0.6;
        box(x[0], y, x[1], y + h);
        box(x[1], y, x[2], y + h);
        box(x[2], y, split, y + h);
        block(x[0], y + 4, x[1] - x[0], p.no, Body, 1, true);
        block(x[1] + 3 + p.indent * 4.5, y + 4, w, p.label, Body, p.bold);
        string value = r ? shown(p.key) : "";
        if (yesNo) { radio(x[2] + 12, y + 15, "Yes", value == "Yes"); radio(x[2] + 62, y + 15, "No", value == "No"); }
        else block(x[2] + 3, y + (h - Body * 1.23) / 2, split - x[2] - 6, value, Body, 0, true);
        if (!p.key2.empty()) { box(split, y, x[3], y + h); string more = shown(p.key2); block(split + 3, y + (h - Body * 1.23) / 2, x[3] - split - 6, more, Body, 0, true); }
        y += h;
    }

    void matrixRow(const Piece& p, const vector<double>& x) {
        const Row* r = p.key.empty() ? nullptr : Form::get().row(p.key);
        string more = p.key2.empty() ? "" : shown(p.key2);
        double w = x[1] - x[0] - 6, lh = high(p.label, w, Body, p.bold), bh = p.key2.empty() ? 0 : boxHeight(more, w - 10) - 6, h = std::max(18.0, lh + 7 + (bh ? bh + 4 : 0));
        if (y + h > Bottom) newPage();
        for (size_t i = 0; i + 1 < x.size(); i++) box(x[i], y, x[i + 1], y + h);
        double e = block(x[0] + 3, y + 3.5, w, p.label, Body, p.bold);
        if (bh) valueBox(x[0] + 6, e + 2, w - 8, bh, more);
        for (size_t i = 1; i + 1 < x.size(); i++) {
            string v;
            if (r && i - 1 < r->cols.size()) v = shown(r->cellKey(r->cols[i - 1]));
            block(x[i] + 3, y + (h - Body * 1.23) / 2, x[i + 1] - x[i] - 6, v, Body, 0, true);
        }
        y += h;
    }

    void grid(const Piece& p) {
        double sum = 0;
        for (double w : p.widths) sum += w;
        double scale = (Right - Left - 8) / sum;
        vector<double> x = { Left + 4 };
        for (double w : p.widths) x.push_back(x.back() + w * scale);
        vector<CellText> head;
        for (const string& h : p.heads) head.push_back({ h, true, true });
        double h = 0;
        for (size_t i = 0; i < head.size(); i++) h = std::max(h, high(head[i].text, x[i + 1] - x[i] - 6, Body, true));
        need(h + 40);
        row(x, head);
        size_t skip = p.key == "cag" ? 1 : 0;
        for (int i = 1, drawn = 0; i < 100; i++) {
            const Row* r = Form::get().row(p.key + "." + std::to_string(i));
            if (!r) break;
            vector<CellText> cells(p.heads.size());
            bool any = false;
            for (size_t c = 0; c < r->cols.size() && c + skip < cells.size(); c++) { cells[c + skip].text = shown(r->cellKey(r->cols[c])); any |= !cells[c + skip].text.empty(); }
            if (!any && (drawn || Form::get().row(p.key + "." + std::to_string(i + 1)))) { if (drawn || i > 1) continue; if (anyRow(p.key)) continue; }
            if (!any && drawn) continue;
            if (skip) cells[0].text = std::to_string(i);
            row(x, cells, 22);
            drawn++;
        }
        y += 14;
    }
    bool anyRow(const string& key) const { for (auto& v : f.values) if (starts(v.first, key + ".") && !v.second.empty()) return true; return false; }

    // ---- The form from top to bottom

    void title() {
        y = 34;
        text(Left, y + 12, "Form No. AOC-4", 13, 1);
        text(452, y + 10, "Form language", 9.5);
        radio(452, y + 30, "English", true);
        radio(520, y + 30, "Hindi", false);
        double e = block(Left, y + 34, 250, "Form for filing financial statement and other documents with the Registrar", Body, 1);
        e = block(Left, e + 1, 250, "[Pursuant to section 137 of the Companies Act, 2013 and sub-rule (1) of Rule 12 of Companies (Accounts) Rules, 2014]");
        e = block(Left, e + 8, 500, "Refer instruction kit for filing the form", Body, 2);
        e = block(Left, e + 6, 500, "All fields marked in * are mandatory", Body, 2);
        e = block(Left, e + 6, 520, "Figures appearing in the e-Form should be entered in Absolute Rupees only. Figures should not be rounded off in any other unit like hundreds, thousands, lakhs, millions or crores", Body, 2);
        y = e + 10;
    }

    void run() {
        title();
        const vector<Piece>& layout = formLayout();
        vector<double> x;
        bool numbered = false;
        for (size_t i = 0; i < layout.size(); i++) {
            const Piece& p = layout[i];
            switch (p.kind) {
            case Piece::Rule: need(20); line(Left, y, Right, y, 1.2); y += 14; break;
            case Piece::Seg: {
                // A heading does not stand alone at the foot of a page.
                size_t next = i + 1;
                double group = 0;
                while (next < layout.size() && layout[next].kind == Piece::Seg) { group += 22; next++; }
                double after = next < layout.size() && layout[next].kind == Piece::Year && !layout[next].mode.empty() ? 190 : 56;
                need(high(p.label, Right - Left, Body + 0.2, true) + group + after);
                y = block(Left, y, Right - Left, p.label, Body + 0.2, 1) + 10;
                break;
            }
            case Piece::Text: {
                double at = Left + p.indent * 4.5;
                need(high(p.label, Right - at, Body, p.bold) + 10);
                y = block(at, y, Right - at, p.label, Body, p.bold) + 10;
                break;
            }
            case Piece::Box: labelled(p, 414, 146, p.key.empty() ? "" : shown(p.key)); break;
            case Piece::Wide: labelled(p, 396, 170, shown(p.key)); break;
            case Piece::Pair: {
                double lh = std::max(high(p.label, 110), high(p.label2, 100));
                need(std::max(lh, 24.0) + 14);
                block(Left, y - 1, 112, p.label);
                valueBox(160, y, 130, 24, shown(p.key));
                block(310, y - 1, 96, p.label2);
                valueBox(414, y, 146, 24, shown(p.key2));
                y += std::max(lh, 24.0) + 14;
                break;
            }
            case Piece::YesNo: case Piece::YesNoNa: case Piece::Pick: choices(p); break;
            case Piece::List: {
                need(p.options.size() * 18.0 + 6);
                string value = shown(p.key);
                for (const string& o : p.options) { radio(Left, y + 8, o, !value.empty() && normal(o) == normal(value)); y += 18; }
                y += 6;
                break;
            }
            case Piece::Grid: grid(p); break;
            case Piece::Year:
                numbered = p.numbered;
                x = numbered ? vector<double>{ 42, 68, 236, 354, 472, 570 } : vector<double>{ 56, 236, 340, 444, 558 };
                yearHead(p, x);
                break;
            case Piece::YearRow: tableRow(p, x, numbered); break;
            case Piece::Single: x = { 56, 84, 420, 558 }; need(50); break;
            case Piece::SingleRow: singleRow(p, x); break;
            case Piece::Matrix: {
                double sum = 0;
                for (double w : p.widths) sum += w;
                x = { Left + 6 };
                for (double w : p.widths) x.push_back(x.back() + w * (Right - Left - 12) / sum);
                vector<CellText> head;
                for (const string& h : p.heads) head.push_back({ h, true, true });
                need(80);
                row(x, head);
                break;
            }
            case Piece::MatrixRow: matrixRow(p, x); break;
            case Piece::End: y += 18; break;
            case Piece::Declare:
                need(90);
                text(Left, y + 14, "I am authorised by the Board of Directors of the Company vide resolution number*");
                valueBox(376, y, 110, 24, shown("dec.res_no"));
                text(492, y + 14, "dated*");
                y += 32;
                valueBox(Left, y, 96, 24, shown("dec.res_date"));
                text(Left + 106, y + 14, "to sign this form and declare that all the requirements of Companies Act, 2013 and the rules");
                y = block(Left, y + 30, Right - Left, "made thereunder in respect of the subject matter of this form and matters incidental thereto have been complied with. I further declare that:") + 10;
                break;
            }
        }
        if (!f.srn.empty()) {
            Piece p;
            need(80);
            line(Left, y, Right, y, 1.2);
            y = block(Left, y + 10, 300, "For Office use only:", Body, 1) + 10;
            p.label = "eForm Service request number (SRN)";
            labelled(p, 414, 146, f.srn);
        }
        // Every page says what it is.
        auto issues = check::run(f);
        size_t errors = (size_t)std::count_if(issues.begin(), issues.end(), [](const Issue& i) { return i.error; });
        string head = errors ? "DRAFT: " + std::to_string(errors) + (errors == 1 ? " point is" : " points are") + " still open" : "";
        for (size_t i = 0; i < pages.size(); i++) {
            auto put = [&](double at, double base, const string& s, int style) { pages[i].ops.push_back({ Op::Text, at, base, 0, 0, 7, style, errors && base < 20 ? 0xB00020u : 0x555555u, s }); };
            if (errors) put(18, 13, head, 1);
            put(18, 784, "Copy for checking and signing off, made with AOC-4 Filler. MCA only accepts the form filled in on its website.", 0);
            string n = "Page " + std::to_string(i + 1) + " of " + std::to_string(pages.size());
            put(594 - textWidth(n, 7, false), 784, n, 0);
        }
    }
};

} // namespace

vector<Page> drawForm(const Filing& f) {
    Drawer d(f);
    d.run();
    return d.pages;
}

} // namespace aoc
