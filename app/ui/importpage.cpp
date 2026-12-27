#include "app.h"
#include "../read/ocr.h"

#include <algorithm>
#include <cmath>
#include <objbase.h>
#include <thread>

namespace aoc::ui {

static string ago(int64_t time) {
    int64_t s = nowMillis() / 1000 - time;
    if (s < 90) return "just now";
    if (s < 3600) return std::to_string(s / 60) + " minutes ago";
    if (s < 86400) { int64_t h = s / 3600; return std::to_string(h) + (h == 1 ? " hour ago" : " hours ago"); }
    int64_t d = s / 86400;
    return d == 1 ? "yesterday" : std::to_string(d) + " days ago";
}

// ---- Reading, beside the window so that it never hangs

void App::readFiles(const vector<string>& paths) {
    if (!filing() || paths.empty()) return;
    if (page != Import) go(Import);
    if (!job) job = std::make_shared<Job>();
    job->left += (int)paths.size();
    job->what = paths.size() == 1 ? "Reading " + baseName(paths[0]) + "…" : "Reading " + std::to_string(paths.size()) + " files…";
    HWND h = window;
    auto mine = job;
    std::thread([h, mine, paths] {
        CoInitializeEx(nullptr, COINIT_MULTITHREADED);
        struct Leave { ~Leave() { CoUninitialize(); } } leave;
        ScanPage scan = windowsScanner();
        ScanPage told = !scan ? scan : ScanPage([&](const string& path, int page) {
            if (mine->stop) throw Fail("Stopped.");
            auto* text = new string("Reading the scan " + baseName(path) + ", page " + std::to_string(page) + "…");
            if (!PostMessageW(h, WM_APP + 3, (WPARAM)mine.get(), (LPARAM)text)) delete text;
            return scan(path, page);
        });
        for (const string& p : paths) {
            if (mine->stop) break;
            auto one = std::make_unique<Loaded>();
            one->path = p;
            try { one->set = readAccounts(p, told); if (one->set.rows.empty() && one->set.facts.empty() && one->set.notes.empty()) one->error = "No figures or company details were found in this file."; }
            catch (const std::bad_alloc&) { one->error = "This file is too large for the memory of this computer."; }
            catch (const std::exception& e) { one->error = e.what(); }
            if (PostMessageW(h, WM_APP + 2, (WPARAM)mine.get(), (LPARAM)one.get())) one.release();
        }
    }).detach();
    refresh();
}

void App::readClipboard() {
    Clip c = clipboard();
    if (!c.files.empty()) { takeFiles(c.files); return; }
    if (trim(c.text).empty() && c.html.empty()) throw Fail("Nothing is copied. Select the figures in Excel or a report, press Ctrl+C, then paste here.");
    if (!filing()) newFiling();
    if (page != Import) go(Import);
    auto one = std::make_unique<Loaded>();
    one->path = "Clipboard";
    try {
        bool table = has(lower(c.html), "<table");
        one->set = readCopied(table ? c.html : c.text, "Clipboard");
        if (table && one->set.rows.empty()) one->set = readCopied(c.text, "Clipboard");
        if (one->set.rows.empty() && one->set.facts.empty()) one->error = "No figures were found in what was copied.";
    } catch (const Fail& e) { one->error = e.what(); }
    if (!job) job = std::make_shared<Job>();
    job->left++;
    SendMessageW(window, WM_APP + 2, (WPARAM)job.get(), (LPARAM)one.release());
}

void App::readOpenTally() {
    Filing& f = *filing();
    auto to = f.date("fy.to"), from = f.date("fy.from");
    if (!to) {
        // The last year that has ended
        Date t = dates::today();
        to = Date{ t.m > 3 ? t.y : t.y - 1, 3, 31 };
        f.set("fy.from", dates::show({ to->y - 1, 4, 1 }));
        f.set("fy.to", dates::show(*to));
        touched();
    }
    if (!from) from = dates::addDays(dates::addMonths(*to, -12), 1);
    if (!job) job = std::make_shared<Job>();
    job->left++;
    job->what = "Reading TallyPrime…";
    HWND h = window;
    auto mine = job;
    string company = *tally;
    Date a = *from, b = *to;
    std::thread([h, mine, company, a, b] {
        auto one = std::make_unique<Loaded>();
        one->path = "TallyPrime";
        try {
            auto now = askTally(tallyRequest(company, a, b), 120000);
            auto last = askTally(tallyRequest(company, dates::addMonths(a, -12), dates::addDays(a, -1)), 120000);
            if (!now) throw Fail("TallyPrime did not answer. Export the report in Tally and drop the file here.");
            vector<Ledger> list = tallyAnswer(*now);
            std::map<string, size_t> at;
            for (size_t i = 0; i < list.size(); i++) at[list[i].name] = i;
            if (last) for (Ledger l : tallyAnswer(*last)) { auto k = at.find(l.name); l.py = l.cy; l.cy.reset(); if (k != at.end()) list[k->second].py = l.py; else list.push_back(l); }
            one->set.source = company.empty() ? "TallyPrime" : company + " in TallyPrime";
            one->set.kind = "Ledgers from TallyPrime";
            one->set.ledgers = true;
            one->set.to = b;
            if (!company.empty()) one->set.facts.push_back({ "co.name", company, "TallyPrime", "", false, true });
            addLedgers(one->set, onlyLedgers(list, true));
            if (one->set.rows.empty()) one->error = "TallyPrime has no balances for this year.";
        } catch (const std::exception& e) { one->error = e.what(); }
        if (PostMessageW(h, WM_APP + 2, (WPARAM)mine.get(), (LPARAM)one.get())) one.release();
    }).detach();
    refresh();
}

// ---- Taking the figures over

void App::discardFigures() { loaded.clear(); if (job) { job->stop = true; job.reset(); } refresh(); scrollTo(0, 0); }

void App::useFigures(bool nextYear) {
    Filing& f = *filing();
    Filing old = f;
    int figures = 0, details = 0;
    vector<string> notes;
    auto choices = store.ledgers(f);
    bool ledgers = false;
    if (nextYear) for (const Loaded& l : loaded) if (l.set.filed && l.set.to) {
        f.set("fy.from", dates::show(dates::addDays(*l.set.to, 1)));
        f.set("fy.to", dates::show(dates::addMonths(*l.set.to, 12)));
        break;
    }
    bool lastYear = false;
    for (const Loaded& l : loaded) {
        if (!l.error.empty()) continue;
        Applied a = apply(l.set, f);
        figures += a.figures;
        details += a.details;
        lastYear |= a.lastYear;
        notes.insert(notes.end(), a.notes.begin(), a.notes.end());
        if (l.set.ledgers) for (const Found& r : l.set.rows) if (!r.minor || !r.target.empty()) { choices[r.label] = r.target; ledgers = true; }
    }
    if (!figures && !details) { f = old; throw Fail("Nothing is chosen to go into the form."); }
    int worked = (int)f.workOut().size();
    before = old;
    if (ledgers && !f.isEmpty()) store.saveLedgers(f, choices);
    loaded.clear();
    touched();
    string text = std::to_string(figures) + (figures == 1 ? " figure" : " figures") + " and " + std::to_string(details) + (details == 1 ? " detail" : " details") + " are in the form" + (lastYear ? ", as last year's" : "") + ".";
    if (worked) text += " " + std::to_string(worked) + " more were worked out from them.";
    for (const string& n : notes) text += " " + n;
    go(Check);
    say(text, false, "Undo", [this] { if (!before) return; *filing() = *before; before.reset(); touched(); go(Import); });
}

// ---- The page

void App::pickTarget(size_t set, size_t row, const string& widget) {
    static const vector<Picker::Entry> heads = [] {
        vector<Picker::Entry> list = { { "", "Do not use", "" } };
        for (auto& s : Form::get().sections) {
            if (s->id == "old" || s->id == "misc") continue;
            string heading;
            for (const Item& i : s->items) {
                if (!i.heading.empty()) heading = i.heading;
                if (!i.row || i.row->isTotal() || i.row->entry || i.row->cols.empty() || !i.row->cols[0].number() || i.row->type == "grid") continue;
                list.push_back({ i.row->key, i.row->label, s->title + (heading.empty() ? "" : ": " + heading) });
            }
        }
        return list;
    }();
    pick(widget, heads, loaded[set].set.rows[row].target, 480, [this, set, row](const string& to) { if (set >= loaded.size() || row >= loaded[set].set.rows.size()) return; Found& f = loaded[set].set.rows[row]; f.target = to; f.hint = ""; refresh(); });
}

double App::loadedCard(size_t n, double x, double y, double w) {
    const Look& k = look();
    Loaded& l = loaded[n];
    FoundSet& s = l.set;
    double top = y, in = x + 20, iw = w - 40;
    size_t frameAt = widgets.size();
    Widget card;
    card.kind = Widget::Paint;
    card.paint = [this](Canvas& c, const Widget& d, bool) { Box b = onScreen(d); c.fill(b, look().panel, 10); c.frame(b, look().line, 10); };
    add(card);
    string id = std::to_string(n);
    y += 16;
    label(0, in, y, iw - 110, baseName(l.path), Type::Bold, 0, false);
    button(0, x + w - 20 - size("Remove", Type::Body).w, y - 2, "drop:" + id, "Remove", Widget::Link, [this, n] { if (n < loaded.size()) loaded.erase(loaded.begin() + (long)n); refresh(); });
    y += 20;
    if (!l.error.empty()) { y += label(0, in, y + 4, iw, l.error, Type::Body, k.bad) + 20; widgets[frameAt].box = { x, top, w, y - top }; return y - top; }
    string what = s.kind;
    if (s.to) what += (what.empty() ? "Year" : ", year") + string(" ended ") + dates::show(*s.to);
    y += label(0, in, y, iw, what, Type::Small, k.soft) + 6;
    if (s.agrees) y += label(0, in, y, iw, "The figures add up to the totals printed in the document.", Type::Small, k.good) + 4;
    for (const string& t : s.notes) y += label(0, in, y, iw, t, Type::Small, k.warn) + 4;
    if (std::any_of(s.rows.begin(), s.rows.end(), [](const Found& r) { return r.scanned; })) y += label(0, in, y, iw, "Read from a scan. Compare every figure with the document.", Type::Small, k.warn) + 4;
    y += 6;
    if (!s.rows.empty() && !s.filed) {
        label(0, in, y + 8, 150, "Amounts are in", Type::Body, 0, false);
        Widget u;
        u.kind = Widget::Choice; u.id = "unit:" + id; u.box = { in + 104, y, 460, 34 };
        u.options = { "Rupees", "Hundreds", "Thousands", "Lakhs", "Crores" };
        static const int64_t units[] = { 1, 100, 1000, 100000, 10000000 };
        for (int i = 0; i < 5; i++) if (units[i] == s.unit) u.text = u.options[(size_t)i];
        u.change = [this, n, options = u.options](const string& v) { for (size_t i = 0; i < options.size(); i++) if (options[i] == v) loaded[n].set.unit = units[i]; refresh(); };
        add(u);
        y += 44;
    }
    if (s.asksStock) {
        Widget box;
        box.kind = Widget::Paint; box.box = { in, y, iw, 58 };
        box.paint = [this](Canvas& c, const Widget& d, bool) { c.fill(onScreen(d), look().warnSoft, 8); };
        add(box);
        label(0, in + 14, y + 11, iw - 220, "Closing stock on the last day", Type::Bold, k.warn, false);
        label(0, in + 14, y + 30, iw - 220, "A trial balance does not contain it. Leave this empty if there is no stock.", Type::Small, k.warn, false);
        Widget f;
        f.kind = Widget::Field; f.id = "stock:" + id; f.number = true; f.align = Align::Right; f.text = s.stock ? num::raw(*s.stock) : ""; f.hint = "0"; f.box = { in + iw - 184, y + 12, 170, 34 };
        f.change = [this, n](const string& v) { auto d = num::parse(v); if (!v.empty() && !d) throw Fail("Type the closing stock as a number."); loaded[n].set.stock = d; refresh(); };
        add(f);
        y += 70;
    }
    // Company details
    int shown = 0;
    for (size_t i = 0; i < s.facts.size(); i++) {
        if (s.filed) break;
        Fact& f = s.facts[i];
        if (!shown++) y += label(0, in, y + 2, iw, "Company details", Type::SmallBold, k.soft) + 6;
        string now = filing()->get(f.key);
        Widget c;
        c.kind = Widget::Check; c.id = "fact:" + id + ":" + std::to_string(i); c.on = f.use; c.box = { in, y, iw * 0.42, 26 };
        c.text = Form::get().labelOf(f.key);
        if (starts(f.key, "fy.") && !has(c.text, "year")) c.text = "Financial year: " + lower(c.text);
        c.click = [this, n, i] { loaded[n].set.facts[i].use = !loaded[n].set.facts[i].use; refresh(); };
        add(c);
        string value = f.value;
        if (!now.empty() && now != f.value) value += "   (now: " + now + ")";
        label(0, in + iw * 0.42 + 12, y + 4, iw * 0.58 - 12, replaceAll(value, "\n", ", "), Type::Body, f.use ? 0 : k.soft, false);
        y += 28;
    }
    if (s.filed) {
        int figures = 0, details = 0;
        for (const Fact& f : s.facts) { const Col* c = nullptr; if (Form::get().find(f.key, &c)) (c->number() ? figures : details)++; }
        y += label(0, in, y, iw, std::to_string(figures) + " figures and " + std::to_string(details) + " answers were read from this form. Choose below which year you want to work on.", Type::Body) + 10;
        widgets[frameAt].box = { x, top, w, y + 8 - top };
        return y + 8 - top;
    }
    // Figures
    if (!s.rows.empty()) {
        double target = std::min(330.0, iw * 0.36), num1 = iw < 700 ? 104 : 118, num2 = num1, name = iw - target - num1 - num2 - 24;
        double c1 = in + name + 8, c2 = c1 + num1 + 4, c3 = c2 + num2 + 12;
        y += 8;
        label(0, in, y, name, s.ledgers ? "Ledger" : "Line in the document", Type::SmallBold, k.soft, false);
        bool lastYear = false;
        if (auto from = filing()->date("fy.from"); from && s.to) lastYear = *s.to == dates::addDays(*from, -1);
        label(0, c1, y, num1, lastYear ? "Last year" : "This year", Type::SmallBold, k.soft, false, Align::Right);
        label(0, c2, y, num2, lastYear ? "Not used" : "Last year", Type::SmallBold, k.soft, false, Align::Right);
        label(0, c3, y, target, "Goes to", Type::SmallBold, k.soft, false);
        y += 22;
        int hidden = 0;
        for (size_t i = 0; i < s.rows.size(); i++) {
            Found& r = s.rows[i];
            if (r.minor && r.target.empty() && !l.all) { hidden++; continue; }
            const Row* head = Form::get().row(r.target);
            bool turn = r.credit && head && head->nature == "dr";
            auto show = [&](const optional<Dec>& v) {
                if (!v) return string();
                Dec d = turn ? -*v : *v;
                if (r.credit && !head) return num::show(d < 0 ? -d : d) + (d < 0 ? " Dr" : " Cr");
                return num::show(d);
            };
            Color ink = r.target.empty() ? k.soft : k.text;
            string under = r.group.empty() ? r.hint : r.hint.empty() ? r.group : r.group + ". " + r.hint;
            // Long names take as many lines as they need: the user has to recognise them.
            double nameH = size(r.label, Type::Body, name).h, rowH = std::max(under.empty() ? 36.0 : 44.0, nameH + (under.empty() ? 12 : 28));
            label(0, in, y + (under.empty() ? (rowH - nameH) / 2 : 4), name, r.label, Type::Body, ink);
            if (!under.empty()) label(0, in, y + 4 + nameH + 2, name, under, Type::Small, r.hint.empty() || r.hint == "As last time" ? k.soft : k.warn, false);
            double ty = y + (rowH - 18) / 2;
            label(0, c1, ty, num1, show(r.cy), Type::Body, ink, false, Align::Right);
            label(0, c2, ty, num2, show(r.py), Type::Body, lastYear ? k.soft : ink, false, Align::Right);
            Widget t;
            t.kind = Widget::Select; t.id = "to:" + id + ":" + std::to_string(i); t.box = { c3, y + (rowH - 32) / 2, target, 32 };
            t.text = head ? head->label : ""; t.hint = "Do not use";
            string wid = t.id;
            t.click = [this, n, i, wid] { pickTarget(n, i, wid); };
            add(t);
            y += rowH;
        }
        if (hidden || l.all) {
            string text = l.all ? "Hide the lines that are not used" : "Show " + std::to_string(hidden) + (hidden == 1 ? " more line" : " more lines") + " that are not used";
            button(0, in, y + 6, "all:" + id, text, Widget::Link, [this, n] { loaded[n].all = !loaded[n].all; refresh(); });
            y += 34;
        }
    }
    y += 12;
    widgets[frameAt].box = { x, top, w, y - top };
    return y - top;
}

void App::importPage() {
    const Look& k = look();
    double x = 32, w = wideness(), y = 26;
    bool any = std::any_of(loaded.begin(), loaded.end(), [](const Loaded& l) { return l.error.empty(); });
    const Loaded* filed = nullptr;
    for (const Loaded& l : loaded) if (l.set.filed && l.set.to && l.error.empty()) filed = &l;
    if (any) bottom(58);
    y += label(0, x, y, w, "Import figures", Type::Title) + 14;

    Widget drop;
    drop.kind = Widget::Area; drop.id = "choose"; drop.box = { x, y, w, loaded.empty() ? 124.0 : 76.0 };
    drop.click = [this] { auto files = askOpen(window, "Choose accounts, a Tally export or an AOC-4", string("Accounts|") + importTypes, true); if (!files.empty()) takeFiles(files); };
    string busyText = job ? job->what : "";
    drop.paint = [this, busyText](Canvas& c, const Widget& d, bool over) {
        const Look& k = look();
        Box b = onScreen(d);
        c.fill(b, over ? k.accentSoft : k.panel, 10);
        c.frame(b, over ? k.accent : k.soft, 10, 1, true);
        double m = b.y + b.h / 2;
        c.text({ b.x + 20, m - 24, b.w - 40, 24 }, busyText.empty() ? "Drop files here, or click to choose them" : busyText, Type::Heading, busyText.empty() ? k.text : k.accent, Align::Center);
        c.text({ b.x + 20, m + 4, b.w - 40, 20 }, busyText.empty() ? "Excel, PDF, scan, photo, Word, CSV, HTML, XML or JSON. Several at once are fine." : "You can go on working meanwhile.", Type::Body, k.soft, Align::Center);
    };
    add(drop);
    y += drop.box.h + 12;
    double bx = x;
    bx += button(0, bx, y, "paste", "Paste a copied table", Widget::Normal, [this] { readClipboard(); }) + 8;
    if (tally) bx += button(0, bx, y, "tally", tally->empty() ? "Read the open TallyPrime" : "Read " + *tally + " from TallyPrime", Widget::Normal, [this] { readOpenTally(); }, !job) + 8;
    y += 52;

    for (size_t i = 0; i < loaded.size(); i++) y += loadedCard(i, x, y, w) + 14;

    if (loaded.empty() && !job) {
        if (!recent.empty()) {
            y += label(0, x, y, w, "New files on this computer", Type::Heading) + 8;
            for (size_t i = 0; i < recent.size(); i++) {
                string path = recent[i].path, when = ago(recent[i].time);
                Widget r;
                r.kind = Widget::Area; r.id = "recent:" + std::to_string(i); r.text = baseName(path); r.box = { x, y, w, 40 };
                r.click = [this, path] { takeFiles({ path }); };
                r.paint = [this, when, path](Canvas& c, const Widget& d, bool over) {
                    const Look& k = look();
                    Box b = onScreen(d);
                    c.fill(b, over ? k.hover : k.panel, 7);
                    c.frame(b, over ? k.accent : k.line, 7);
                    c.text({ b.x + 14, b.y, b.w * 0.55, b.h }, d.text, Type::Body, k.text);
                    c.text({ b.x + b.w * 0.55 + 20, b.y, b.w * 0.25, b.h }, baseName(folderOf(path)), Type::Small, k.soft);
                    c.text({ b.r() - 154, b.y, 140, b.h }, when, Type::Small, k.soft, Align::Right);
                };
                add(r);
                y += 46;
            }
            y += 16;
        }
        y += label(0, x, y, w, "From TallyPrime", Type::Heading) + 6;
        for (const char* t : { "1.  Open Trial Balance, or Balance Sheet and Profit & Loss, for the whole year.", "2.  Press Alt+E, choose Current, and pick Excel as the file format. PDF, HTML, XML and JSON work as well.", "3.  Drop the saved file here. No server or port has to be switched on in Tally." }) y += label(0, x, y, w, t) + 4;
        y += label(0, x, y + 2, w, "With F12 > Show previous year, both years come along in one file.", Type::Small, k.soft) + 22;
        y += label(0, x, y, w, "From last year's filing", Type::Heading) + 6;
        y += label(0, x, y, w, "The PDF of a filed AOC-4 gives the company details, the signatories and last year's figures.") + 20;
    }
    panes[0].content = y + 20;

    if (any) {
        double b = x;
        if (filed) {
            Date to = *filed->set.to, next = dates::addMonths(to, 12);
            auto name = [](const Date& d) { char s[24]; snprintf(s, sizeof s, "FY %d-%02d", d.m > 3 ? d.y : d.y - 1, (d.m > 3 ? d.y + 1 : d.y) % 100); return string(s); };
            if (auto mine = filing()->date("fy.to"); mine && !filing()->isEmpty()) b += button(3, b, 12, "use", *mine == to ? "Use this form" : "Use as last year's form", Widget::Primary, [this] { useFigures(); }, !job) + 8;
            else {
                b += button(3, b, 12, "use", "Start " + name(next) + " from it", Widget::Primary, [this] { useFigures(true); }, !job) + 8;
                b += button(3, b, 12, "same", "Open it as " + name(to), Widget::Normal, [this] { useFigures(false); }, !job) + 8;
            }
        }
        else b += button(3, b, 12, "use", "Use these figures", Widget::Primary, [this] { useFigures(); }, !job) + 8;
        button(3, b, 12, "discard", "Discard", Widget::Quiet, [this] { discardFigures(); });
    }
}

} // namespace aoc::ui
