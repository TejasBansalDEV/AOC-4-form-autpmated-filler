#include "app.h"

#include <algorithm>
#include <cmath>

namespace aoc::ui {

void App::checkPage() {
    const Look& k = look();
    Filing& f = *filing();
    double x = 32, w = wideness(), y = 26;
    y += label(0, x, y, w, "Check", Type::Title) + 6;
    int errors = (int)std::count_if(issues.begin(), issues.end(), [](const Issue& i) { return i.error; }), warnings = (int)issues.size() - errors;
    string text = !errors ? "Nothing is missing and everything adds up." : errors == 1 ? "1 point must be settled before the form is complete." : std::to_string(errors) + " points must be settled before the form is complete.";
    y += label(0, x, y, w, text, Type::Body, errors ? 0 : k.good) + 4;
    string why;
    if (auto due = check::dueDate(f, why)) y += label(0, x, y, w, "Last day to file without a late fee: " + dates::show(*due) + ". " + why, Type::Body, k.soft) + 4;
    y += 14;

    vector<string> empty = f.emptyAmounts();
    Filing trial = f;
    size_t can = trial.workOut().size();
    if (can || !empty.empty()) {
        Widget b;
        b.kind = Widget::Paint; b.box = { x, y, w, 66 };
        b.paint = [this](Canvas& c, const Widget& d, bool) { Box s = onScreen(d); c.fill(s, look().panel, 10); c.frame(s, look().line, 10); };
        add(b);
        double bx = x + 16;
        if (can) bx += button(0, bx, y + 16, "work", "Fill " + std::to_string(can) + (can == 1 ? " box" : " boxes") + " that follow from others", Widget::Normal, [this] { Filing old = *filing(); size_t n = filing()->workOut().size(); touched(); say(std::to_string(n) + (n == 1 ? " box was" : " boxes were") + " filled.", false, "Undo", [this, old] { *filing() = old; touched(); }); }) + 10;
        if (!empty.empty()) button(0, bx, y + 16, "zeros", "Put 0 in " + std::to_string(empty.size()) + (empty.size() == 1 ? " empty amount box" : " empty amount boxes"), Widget::Normal, [this] { Filing old = *filing(); for (const string& key : filing()->emptyAmounts()) filing()->set(key, "0", "No amount in the accounts"); touched(); say("The empty amount boxes hold 0 now. MCA wants a figure in each of them.", false, "Undo", [this, old] { *filing() = old; touched(); }); });
        y += 84;
    }

    auto list = [&](bool error, const string& title) {
        if (!(error ? errors : warnings)) return;
        y += label(0, x, y, w, title, Type::Heading) + 8;
        const Section* last = nullptr;
        for (size_t n = 0; n < issues.size(); n++) {
            const Issue& i = issues[n];
            if (i.error != error) continue;
            if (i.section() != last && i.section()) { last = i.section(); y += label(0, x, y + 4, w, last->title, Type::SmallBold, k.soft) + 8; }
            double h = std::max(36.0, size(i.text, Type::Body, w - 60).h + 16);
            string key = i.key;
            Widget r;
            r.kind = Widget::Area; r.id = "i:" + std::to_string(n); r.text = i.text; r.box = { x, y, w, h };
            r.click = [this, key] { goTo(key); };
            r.paint = [this, error](Canvas& c, const Widget& d, bool over) {
                const Look& k = look();
                Box b = onScreen(d);
                c.fill(b, over ? k.hover : k.panel, 7);
                c.frame(b, over ? k.accent : k.line, 7);
                c.circle(b.x + 18, b.y + b.h / 2, 3.5, error ? k.bad : k.warn, true);
                c.text({ b.x + 34, b.y + 8, b.w - 60, b.h - 14 }, d.text, Type::Body, k.text, Align::Left, true);
                c.path({ { b.r() - 18, b.y + b.h / 2 - 4 }, { b.r() - 14, b.y + b.h / 2 }, { b.r() - 18, b.y + b.h / 2 + 4 } }, k.soft, 1.5);
            };
            add(r);
            y += h + 5;
        }
        y += 14;
    };
    list(true, "To settle");
    list(false, "To look at");
    auto also = check::alsoNeeded(f);
    if (!also.empty() && !f.isEmpty()) {
        y += label(0, x, y, w, "Also needed with this filing", Type::Heading) + 8;
        for (const string& a : also) y += label(0, x, y, w, a) + 6;
    }
    button(0, x, y + 14, "next", "Next: Create the form", Widget::Primary, [this] { go(Out); });
    panes[0].content = y + 90;
}

// ---- What comes out

void App::savePdf(const string& path, bool old) { commit(); writeFile(path, old ? oldFormPdf(*filing()) : makePdf(drawForm(*filing()), "Form AOC-4, " + filing()->company() + ", " + filing()->year())); }
void App::saveValues(const string& path) { commit(); writeFile(path, valuesBook(*filing())); }

void App::openTemplate(const string& path) {
    string bytes = readFile(path);
    Book book = Book::read(bytes, baseName(path));
    string id = layoutId(book);
    auto list = suggestPlaces(book, *filing(), store.cells(id));
    if (std::none_of(list.begin(), list.end(), [](const Place& p) { return !p.cell.empty(); })) throw Fail("No box of Form AOC-4 was recognised in " + baseName(path) + ". Choose the Excel file that MCA's website gives for this form.");
    templatePath = path;
    templateId = id;
    places = std::move(list);
    missingOnly = false;
    go(Cells);
}

void App::fillTemplate(const string& path) {
    commit();
    FillResult r = fillBook(templatePath, path, places);
    Store::Map cells;
    for (const Place& p : places) if (!p.cell.empty()) cells[p.key] = p.sheet + "!" + p.cell;
    store.saveCells(templateId, cells);
    string text = std::to_string(r.written) + " values are in " + baseName(path) + ".";
    if (!r.skipped.empty()) { text += " Not written: " + r.skipped[0]; if (r.skipped.size() > 1) text += ", and " + std::to_string(r.skipped.size() - 1) + " more"; text += "."; }
    say(text, false, "Open", [path] { openWith(path); });
}

void App::outPage() {
    const Look& k = look();
    Filing& f = *filing();
    double x = 32, w = wideness(), y = 26;
    y += label(0, x, y, w, "Create the form", Type::Title) + 6;
    int errors = (int)std::count_if(issues.begin(), issues.end(), [](const Issue& i) { return i.error; });
    if (errors) {
        string t = std::to_string(errors) + (errors == 1 ? " point is" : " points are") + " still open, so the form is marked as a draft.";
        double tw = size(t, Type::Body).w;
        label(0, x, y + 4, tw + 4, t, Type::Body, k.warn, false);
        button(0, x + tw + 12, y + 1, "tocheck", "Show them", Widget::Link, [this] { go(Check); });
        y += 30;
    }
    y += 8;
    auto card = [&](const string& title, const string& text, const vector<std::tuple<string, string, int, std::function<void()>>>& buttons) {
        double room = w - 40, bw = 0;
        for (auto& b : buttons) bw += size(std::get<1>(b), std::get<2>(b) == Widget::Primary ? Type::Bold : Type::Body).w + 36;
        double tw = room - bw - 20, h = std::max(66.0, 40 + size(text, Type::Small, tw).h + 14);
        Widget b;
        b.kind = Widget::Paint; b.box = { x, y, w, h };
        b.paint = [this](Canvas& c, const Widget& d, bool) { Box s = onScreen(d); c.fill(s, look().panel, 10); c.frame(s, look().line, 10); };
        add(b);
        label(0, x + 20, y + 14, tw, title, Type::Bold);
        label(0, x + 20, y + 36, tw, text, Type::Small, k.soft);
        double bx = x + w - 20 - bw + 8;
        for (auto& i : buttons) bx += button(0, bx, y + (h - 34) / 2, std::get<0>(i), std::get<1>(i), std::get<2>(i), std::get<3>(i)) + 8;
        y += h + 10;
    };
    auto save = [this](bool old) {
        commit();
        string path = askSave(window, "Save the form", fileNameFor(*filing(), old ? " (form of 2015).pdf" : ".pdf"), "PDF|*.pdf");
        if (path.empty()) return;
        savePdf(path, old);
        say(baseName(path) + " is saved.", false, "Open", [path] { openWith(path); });
    };
    card("Filled Form AOC-4 as PDF", "All boxes in the layout of MCA's present form, to print and compare. MCA itself takes the form only on its website.", { { "pdf", "Save PDF", Widget::Primary, [save] { save(false); } } });
    card("The 8-page form of 2015, filled", "Your figures on the older blank AOC-4. MCA no longer accepts this version for new filings.", { { "oldpdf", "Save PDF", Widget::Normal, [save] { save(true); } } });
    card("Fill in the MCA website", "A small window stays over the browser. Click a field there and press F8: the value is typed for you.", { { "helper", "Open helper", Widget::Normal, [this] { openHelperNow(true); } } });
    card("Fill MCA's Excel file", "For the Excel files that the website gives you to fill offline. You see every cell before anything is written.", { { "template", "Choose file", Widget::Normal, [this] { auto files = askOpen(window, "Choose MCA's Excel file", "Excel|*.xlsx;*.xlsm", false); if (!files.empty()) openTemplate(files[0]); } } });
    card("All values as an Excel file", "One line for each box, with the place each figure came from.", { { "values", "Save Excel", Widget::Normal, [this] {
        commit();
        string path = askSave(window, "Save the values", fileNameFor(*filing(), " values.xlsx"), "Excel|*.xlsx");
        if (path.empty()) return;
        saveValues(path);
        say(baseName(path) + " is saved.", false, "Open", [path] { openWith(path); });
    } } });

    y += 14;
    y += label(0, x, y, w, "After filing", Type::Heading) + 10;
    label(0, x, y + 8, 60, "SRN", Type::Body, 0, false);
    Widget s;
    s.kind = Widget::Field; s.id = "srn"; s.text = f.srn; s.hint = "From the website"; s.box = { x + 60, y, 200, 34 };
    s.change = [this](const string& v) { filing()->srn = upper(v); if (!v.empty() && filing()->status != "Filed") { filing()->status = "Filed"; say("The SRN is kept and the filing is marked as filed."); } touched(); };
    add(s);
    double nw = button(0, x + 276, y, "nextyear", "Start next year from this one", Widget::Normal, [this] {
        commit();
        saveNow();
        filings.push_back(filing()->nextYear());
        current = (int)filings.size() - 1;
        before.reset();
        loaded.clear();
        touched();
        go(Import);
        say("This is " + filing()->year() + " of " + filing()->company() + ". Last year's figures are in place.");
    });
    double rw = size("Remove this filing", Type::Body).w + 28;
    if (x + w - rw < x + 276 + nw + 24) y += 44;          // on a line of its own when there is no room
    button(0, x + w - rw, y, "remove", "Remove this filing", Widget::Danger, [this] {
        if (!confirm(window, "Remove " + filing()->company() + ", " + filing()->year() + "?", "A copy stays in the folder \"deleted\" of the program's data.")) return;
        KillTimer(window, 2);
        store.remove(*filing());
        filings.erase(filings.begin() + current);
        current = -1;
        dirty = false;
        go(Home);
    });
    y += 66;

    y += label(0, x, y, w, "Preview", Type::Heading) + 10;
    double pw = std::min(w, 760.0);
    for (size_t i = 0; i < preview.size(); i++) {
        double ph = pw * preview[i].height / preview[i].width;
        Widget p;
        p.kind = Widget::Paint; p.id = "page:" + std::to_string(i); p.stop = false; p.enabled = false; p.box = { x, y, pw, ph };
        p.paint = [this, i](Canvas& c, const Widget& d, bool) { Box b = onScreen(d); if (i < preview.size()) c.page(b, preview[i]); c.frame(b, look().line); };
        add(p);
        y += ph + 16;
    }
    panes[0].content = y + 20;
}

// ---- MCA's Excel file

void App::cellsPage() {
    const Look& k = look();
    bottom(58);
    double x = 32, w = wideness(), y = 26;
    y += label(0, x, y, w, baseName(templatePath), Type::Title) + 6;
    int have = 0, without = 0;
    for (const Place& p : places) if (!p.value.empty()) (p.cell.empty() ? without : have)++;
    y += label(0, x, y, w, std::to_string(have) + " values have a cell to go to" + (without ? ", " + std::to_string(without) + " have none" : "") + ". Look them over. A cell is written as Sheet!B12, and your changes are remembered for the next company.", Type::Body, k.soft) + 10;
    Widget m;
    m.kind = Widget::Check; m.id = "missing"; m.on = missingOnly; m.text = "Show only values without a cell"; m.box = { x, y, size(m.text, Type::Body).w + 30, 28 };
    m.click = [this] { missingOnly = !missingOnly; refresh(); };
    add(m);
    y += 42;
    double name = w - 160 - 220 - 120 - 36, c1 = x + name + 12, c2 = c1 + 160 + 12, c3 = c2 + 220 + 12;
    label(0, x, y, name, "Box of the form", Type::SmallBold, k.soft, false);
    label(0, c1, y, 160, "Value", Type::SmallBold, k.soft, false);
    label(0, c2, y, 220, "Cell", Type::SmallBold, k.soft, false);
    label(0, c3, y, 120, "In the file now", Type::SmallBold, k.soft, false);
    y += 24;
    int shown = 0;
    for (size_t i = 0; i < places.size(); i++) {
        const Place& p = places[i];
        if (p.value.empty() || (missingOnly && !p.cell.empty())) continue;
        shown++;
        double h = std::max(34.0, size(p.label, Type::Body, name).h);
        label(0, x, y + (h - size(p.label, Type::Body, name).h) / 2, name, p.label);
        auto n = num::parse(p.value);
        label(0, c1, y + (h - 18) / 2, 160, n && p.value.size() < 16 ? num::show(*n) : p.value, Type::Body, 0, false);
        Widget c;
        c.kind = Widget::Field; c.id = "cell:" + p.key; c.text = p.cell.empty() ? "" : p.sheet + "!" + p.cell; c.hint = "No cell"; c.box = { c2, y + (h - 34) / 2, 220, 34 };
        c.change = [this, i](const string& v) {
            Place& p = places[i];
            size_t bang = v.rfind('!');
            int r, col;
            if (v.empty()) { p.sheet = p.cell = p.now = ""; }
            else {
                string sheet = bang == string::npos ? p.sheet : v.substr(0, bang), cell = upper(bang == string::npos ? v : v.substr(bang + 1));
                Book book = Book::read(readFile(templatePath), baseName(templatePath));
                const Sheet* s = nullptr;
                for (const Sheet& one : book.sheets) if (lower(one.name) == lower(sheet) || (sheet.empty() && !s)) s = &one;
                if (!s || !parseRef(cell, r, col)) throw Fail("There is no cell " + v + " in this file. Write it as Sheet!B12.");
                p.sheet = s->name; p.cell = cell; p.now = cellNow(book, s->name, cell);
            }
            refresh();
        };
        add(c);
        label(0, c3, y + (h - 18) / 2, 120, p.now, Type::Small, k.soft, false);
        y += h + 6;
    }
    if (!shown) label(0, x, y, w, "Every value has a cell.", Type::Body, k.good);
    panes[0].content = y + 40;
    double bx = x;
    bx += button(3, bx, 12, "fill", "Save the filled file", Widget::Primary, [this] {
        commit();
        string ext = extension(templatePath), path = askSave(window, "Save the filled file", fileNameFor(*filing(), ext), "Excel|*" + ext);
        if (!path.empty()) fillTemplate(path);
    }) + 8;
    button(3, bx, 12, "backout", "Back", Widget::Quiet, [this] { go(Out); });
}

} // namespace aoc::ui
