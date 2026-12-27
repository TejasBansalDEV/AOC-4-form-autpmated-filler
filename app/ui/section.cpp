#include "app.h"

#include <algorithm>

namespace aoc::ui {

static const vector<string> YesNo = { "Yes", "No" }, YesNoNa = { "Yes", "No", "Not applicable" };

/// One box with its control. Returns the height.
double App::field(const Row& r, const Col& c, double x, double y, double w, int lines) {
    const Look& k = look();
    const Filing& f = *filing();
    string key = r.cellKey(c), value = f.get(key);
    Widget b;
    b.id = key;
    b.box = { x, y, w, lines > 1 ? 14 + 19.0 * lines : 34 };
    b.text = value;
    bool scanned = f.unconfirmed.count(key) > 0;
    for (const Issue& i : issues) if (i.key == key && !value.empty()) b.frame = i.error ? k.bad : k.warn;
    if (scanned) b.frame = k.warn;
    if (r.isTotal()) {
        Widget t;
        t.id = "t:" + key; t.kind = Widget::Paint; t.box = b.box; t.enabled = false; t.stop = false;
        auto v = f.amount(key);
        t.text = v ? num::show(*v) : "";
        t.paint = [this](Canvas& cv, const Widget& d, bool) { const Look& k = look(); Box s = onScreen(d); cv.fill(s, k.hover, 5); cv.text(s.in(9, 0), d.text, Type::Bold, k.text, Align::Right); };
        add(t);
        return 34;
    }
    auto change = [this, key](const string& v) { setValue(key, v); };
    if (c.type == "yn" || c.type == "yna" || c.type == "opt") {
        b.options = c.type == "yn" ? YesNo : c.type == "yna" ? YesNoNa : r.options;
        double need = 0;
        for (const string& o : b.options) need = std::max(need, size(o, Type::Bold).w + 24);
        if (need * (double)b.options.size() <= w) { b.kind = Widget::Choice; b.box.w = std::max(need, 74.0) * (double)b.options.size(); b.change = change; }
        else {
            b.kind = Widget::Select;
            b.hint = "Choose";
            vector<Picker::Entry> list = { { "", "(empty)", "" } };
            for (const string& o : b.options) list.push_back({ o, o, "" });
            b.click = [this, key, list, value, w] { pick(key, list, value, w, [this, key](const string& v) { setValue(key, v); }); };
        }
        add(b);
        return 34;
    }
    b.kind = Widget::Field;
    b.change = change;
    b.number = c.number();
    b.multi = lines > 1;
    if (c.number() && c.type != "text") b.align = Align::Right;
    if (c.type == "date") { b.hint = "dd/mm/yyyy"; b.box.w = std::min(w, 150.0); }
    else if (c.type == "file") {
        b.box.w = w - 92;
        button(0, x + w - 84, y, "pick:" + key, "Choose", Widget::Normal, [this, key] { auto files = askOpen(window, "Choose the attachment", "PDF|*.pdf", false); if (!files.empty()) setValue(key, baseName(files[0])); }, true, 84);
    }
    add(b);
    if (scanned) {
        Widget t;
        t.kind = Widget::Area; t.id = "ok:" + key; t.stop = false;
        t.box = c.number() ? Box{ b.box.x + 5, y + 5, 24, 24 } : Box{ b.box.r() - 29, y + 5, 24, 24 };
        t.click = [this, key] { filing()->unconfirmed.erase(key); touched(); };
        t.paint = [this](Canvas& cv, const Widget& d, bool over) { const Look& k = look(); Box s = onScreen(d); cv.fill(s, over ? k.accent : k.warnSoft, 4); cv.path({ { s.x + 7, s.y + 12.5 }, { s.x + 10.5, s.y + 16 }, { s.x + 17, s.y + 8 } }, over ? k.onAccent : k.warn, 1.8); };
        add(t);
    }
    return b.box.h;
}

void App::section() {
    const Look& k = look();
    const Form& form = Form::get();
    const Section& s = *form.section(part);
    Filing& f = *filing();
    bottom(34);
    double x = 32, y = 26, w = wideness();
    y += label(0, x, y, w, s.title, Type::Title) + 6;
    if (s.id == "old") y += label(0, x, y, w, "These boxes are only on the 8-page form of 2015. MCA's present form does not ask for them.", Type::Body, k.soft) + 6;

    vector<string> scanned;
    for (const Row* r : s.rows) for (const Col& c : r->cols) if (f.unconfirmed.count(r->cellKey(c))) scanned.push_back(r->cellKey(c));
    if (!scanned.empty()) {
        Widget b;
        b.kind = Widget::Paint; b.box = { x, y + 8, w, 50 };
        b.paint = [this](Canvas& c, const Widget& d, bool) { c.fill(onScreen(d), look().warnSoft, 8); };
        add(b);
        label(0, x + 16, y + 24, w - 260, scanned.size() == 1 ? "One value here was read from a scan. Compare it with the document." : std::to_string(scanned.size()) + " values here were read from a scan. Compare them with the document.", Type::Body, k.warn, false);
        double bw = size("I have compared them", Type::Body).w + 28;
        button(0, x + w - bw - 8, y + 16, "okall", "I have compared them", Widget::Normal, [this, scanned] { for (const string& key : scanned) filing()->unconfirmed.erase(key); touched(); });
        y += 66;
    }
    bool years = std::any_of(s.rows.begin(), s.rows.end(), [](const Row* r) { return r->isYear() && r->cols.size() > 2; });
    if (years) {
        Widget c;
        c.kind = Widget::Check; c.id = "reasons"; c.text = "Show the column for reasons why last year's figure changed"; c.on = reasons; c.box = { x, y + 4, size(c.text, Type::Body).w + 30, 28 };
        c.click = [this] { reasons = !reasons; refresh(); };
        add(c);
        y += 38;
    }
    bool below = reasons && w < 800;    // no room beside the amounts
    double amount = reasons || w < 640 ? 128 : 160, why = reasons && !below ? 180 : 0;
    auto cy = f.date("fy.to"), from = f.date("fy.from");
    string head1 = cy ? dates::show(*cy) : "This year", head2 = from ? dates::show(dates::addDays(*from, -1)) : "Last year";
    if (auto p = f.date("fy.pto")) head2 = dates::show(*p);

    const Item* pending = nullptr;      // a heading waits for a row that is shown
    bool table = false;                 // the heading of the columns is there
    string headed;                      // the group whose columns have their names
    auto problems = [&](const Row& r, double left) {
        for (const Issue& i : issues) {
            const Col* c = nullptr;
            const Row* at = form.find(i.key, &c);
            if (at != &r) continue;
            bool filled = r.isTotal() || !f.get(i.key).empty();
            if (!filled) continue;
            y += label(0, left, y, x + w - left, i.text, Type::Small, i.error ? k.bad : k.warn) + 4;
        }
    };
    for (size_t n = 0; n < s.items.size(); n++) {
        const Item& i = s.items[n];
        if (!i.heading.empty()) { pending = &i; table = false; continue; }
        if (!i.note.empty()) { bool shown = n + 1 < s.items.size() && s.items[n + 1].row && f.applies(*s.items[n + 1].row); if (shown || !pending) y += label(0, x, y + 6, w, i.note, Type::Small, k.soft) + 12; continue; }
        const Row& r = *i.row;
        if (!f.applies(r)) continue;
        if (pending) { y += 18; y += label(0, x, y, w, pending->heading, Type::Heading) + 8; pending = nullptr; }
        double left = x + 62;
        if (r.isYear()) {
            double c1 = x + w - why - 2 * amount - (why > 0 ? 16 : 8), c2 = c1 + amount + 8;
            if (!table) {
                label(0, c1, y, amount - 9, head1, Type::SmallBold, k.soft, false, Align::Right);
                label(0, c2, y, amount - 9, head2, Type::SmallBold, k.soft, false, Align::Right);
                if (why > 0) label(0, c2 + amount + 8, y, why, "Reason for change", Type::SmallBold, k.soft, false);
                y += 22;
                table = true;
            }
            double room = c1 - left - 16, h = size(r.label, r.isTotal() ? Type::Bold : Type::Body, room).h, row = std::max(34.0, h + 6);
            label(0, x, y + 10, 58, r.no, Type::Small, k.soft, false);
            label(0, left, y + std::max(0.0, (row - h) / 2), room, r.label, r.isTotal() ? Type::Bold : Type::Body);
            field(r, r.cols[0], c1, y, amount);
            field(r, r.cols[1], c2, y, amount);
            if (why > 0 && r.cols.size() > 2) field(r, r.cols[2], c2 + amount + 8, y, why);
            y += row + 6;
            if (below && r.cols.size() > 2) { label(0, left, y + 9, c1 - left - 16, "Reason for change", Type::Small, k.soft, false); field(r, r.cols[2], c1, y, 2 * amount + 8); y += 46; }
            problems(r, left);
            continue;
        }
        table = false;
        if (r.cols.size() > 1) {
            // A table when there is room for one
            double each = 146, wide = (each + 8) * (double)r.cols.size();
            if (!r.entry && w - 62 - wide >= 200) {
                double c1 = x + w - wide + 8, room = c1 - left - 16;
                if (headed != r.group) {
                    for (size_t c = 0; c < r.cols.size(); c++) label(0, c1 + (each + 8) * (double)c, y, each - 9, r.cols[c].label, Type::SmallBold, k.soft, false, r.cols[c].number() ? Align::Right : Align::Left);
                    y += 22;
                    headed = r.group;
                }
                double h = size(r.label, r.isTotal() ? Type::Bold : Type::Body, room).h, row = std::max(34.0, h + 6);
                label(0, x, y + 10, 58, r.no, Type::Small, k.soft, false);
                label(0, left, y + std::max(0.0, (row - h) / 2), room, r.label, r.isTotal() ? Type::Bold : Type::Body);
                for (size_t c = 0; c < r.cols.size(); c++) field(r, r.cols[c], c1 + (each + 8) * (double)c, y, each);
                y += row + 6;
                problems(r, left);
                continue;
            }
            // Boxes with their names above them, as many on a line as fit
            bool used = false;
            for (const Col& c : r.cols) used |= !f.output(r.cellKey(c)).empty();
            string name = r.entry ? r.label.substr(r.label.find(' ') + 1) : r.label;
            if (!r.entry) { label(0, x, y + 1, 58, r.no, Type::Small, k.soft, false); y += label(0, left, y, w - 62, r.label, r.isTotal() ? Type::Bold : Type::Body) + 4; }
            else label(0, x, y + 24, 40, name + ".", Type::Bold, used ? 0 : k.soft, false);
            double bx = left, line = 0;
            for (const Col& c : r.cols) {
                double bw = c.type == "date" ? 130 : c.type == "num" || c.type == "code" ? 120 : c.number() ? 150 : c.suffix == "id" || starts(c.suffix, "code") ? 140 : c.suffix == "role" ? 170 : r.cols.size() <= 3 ? 330 : 220;
                if (bx + bw > x + w) { bx = left; y += line + 6; line = 0; }
                label(0, bx, y, bw, c.label, Type::Small, k.soft, false);
                field(r, c, bx, y + 18, bw);
                line = 52;
                bx += bw + 8;
            }
            y += line + 12;
            problems(r, left);
            continue;
        }
        const Col& c = r.cols[0];
        double room = std::min(400.0, w * 0.46) - 62, h = size(r.label, Type::Body, room).h, bx = x + 62 + room + 20, bw = x + w - bx;
        label(0, x, y + 10, 58, r.no, Type::Small, k.soft, false);
        double pad = std::max(0.0, (34 - h) / 2);
        label(0, left, y + pad, room, r.label, r.isTotal() ? Type::Bold : Type::Body);
        double fh = field(r, c, bx, y, c.number() ? 200 : bw, c.type == "long" ? 3 : 1);
        y += std::max(h + pad, fh) + 8;
        problems(r, bx);
    }
    y += 22;
    auto& all = form.sections;
    for (size_t i = 0; i < all.size(); i++) if (all[i]->id == s.id) {
        bool last = i + 1 >= all.size() || all[i + 1]->id == "old";
        string to = last ? "" : all[i + 1]->id;
        button(0, x, y, "next", last ? "Next: Check" : "Next: " + all[i + 1]->title, Widget::Primary, [this, to] { if (to.empty()) go(Check); else go(Part, to); });
    }
    panes[0].content = y + 34 + 40;
    label(3, x, 9, panes[3].box.w - 64, note.empty() ? "Enter or Tab goes to the next box, the arrow keys go up and down." : note, Type::Small, k.soft, false);
}

} // namespace aoc::ui
