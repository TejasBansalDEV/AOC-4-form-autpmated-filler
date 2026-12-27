#include "app.h"

#include <algorithm>
#include <cmath>
#include <thread>
#include <shellapi.h>

namespace aoc::ui {

App::App(const string& folder) : store(folder) {
    useDark(store.option("dark") == "1" || (store.option("dark").empty() && fileExists(joinPath(folder, "dark.txt"))));
    filings = store.all();
}

bool App::start(bool visible) {
    if (!open(L"AOC-4 Filler", WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN, 0, CW_USEDEFAULT, CW_USEDEFAULT, 10, 10, nullptr)) return false;
    MONITORINFO m{};
    m.cbSize = sizeof m;
    GetMonitorInfoW(MonitorFromWindow(window, MONITOR_DEFAULTTOPRIMARY), &m);
    RECT a = m.rcWork;
    int w = std::min((int)(1240 * scale), (int)(a.right - a.left)), h = std::min((int)(840 * scale), (int)(a.bottom - a.top));
    SetWindowPos(window, nullptr, a.left + (a.right - a.left - w) / 2, a.top + (a.bottom - a.top - h) / 2, w, h, SWP_NOZORDER);
    DragAcceptFiles(window, TRUE);
    refresh();
    if (visible) { ShowWindow(window, w >= a.right - a.left ? SW_SHOWMAXIMIZED : SW_SHOW); SetForegroundWindow(window); }
    if (!store.unreadable.empty()) say(std::to_string(store.unreadable.size()) + (store.unreadable.size() == 1 ? " saved filing is" : " saved filings are") + " damaged and could not be opened: " + store.unreadable[0] + ". The file is still in " + joinPath(store.root, "filings") + ".", true);
    return true;
}

// ---- Moving around

double App::wideness() const { return std::min(940.0, panes[0].box.w - 64); }

void App::go(PageId to, const string& section) {
    commit();
    end();
    focus.clear();
    hush();
    bool same = page == to && (section.empty() || part == section);
    page = to;
    if (!section.empty()) part = section;
    note.clear();
    if (to == Import) {
        recent = recentFiles(3, 6);
        // A TallyPrime that is open and listens can be read directly. Nobody has to set this up.
        HWND h = window;
        std::thread([h] { auto c = openCompany(); if (c) { auto* s = new string(*c); if (!PostMessageW(h, WM_APP + 5, 0, (LPARAM)s)) delete s; } }).detach();
    }
    if (to == Part) { reasons = false; for (const Row* r : Form::get().section(part)->rows) if (r->isYear() && filing() && !filing()->get(r->key + ".why").empty()) reasons = true; }
    if (to == Out && filing()) preview = drawForm(*filing());
    refresh();
    if (!same) scrollTo(0, 0);
}

void App::openFiling(const string& id) {
    for (size_t i = 0; i < filings.size(); i++) if (filings[i].id == id) {
        current = (int)i;
        before.reset();
        loaded.clear();
        dirty = false;
        savedAt.clear();
        recount();
        go(Part, "company");
    }
}

void App::newFiling() {
    filings.push_back(Filing());
    current = (int)filings.size() - 1;
    before.reset();
    loaded.clear();
    dirty = false;
    savedAt.clear();
    recount();
    go(Import);
}

void App::goHome() {
    commit();
    saveNow();
    summaries.clear();
    if (filing() && filing()->isEmpty()) filings.erase(filings.begin() + current);
    current = -1;
    loaded.clear();
    before.reset();
    if (job) { job->stop = true; job.reset(); }
    go(Home);
}

void App::goTo(const string& key) {
    const Row* r = Form::get().find(key);
    if (!r) r = Form::get().row(key);
    if (!r) return;
    go(Part, r->section->id);
    keys = true;
    string id = find(key) ? key : r->cellKey(r->cols[0]);
    if (find(id)) focusOn(id); else if (const Widget* w = find("t:" + key)) show(*w);
}

// ---- Values

void App::recount() { issues = filing() ? check::run(*filing()) : vector<Issue>(); }

void App::touched() {
    dirty = true;
    recount();
    SetTimer(window, 2, 800, nullptr);
    refresh();
}

void App::saveNow() {
    KillTimer(window, 2);
    if (!dirty || !filing() || filing()->isEmpty()) return;
    store.save(*filing());
    dirty = false;
    SYSTEMTIME t;
    GetLocalTime(&t);
    char s[40];
    snprintf(s, sizeof s, "Saved at %02d:%02d", t.wHour, t.wMinute);
    savedAt = s;
    if (window) InvalidateRect(window, nullptr, FALSE);
}

void App::setValue(const string& key, const string& value) {
    Filing* f = filing();
    const Col* c = nullptr;
    if (!f || !Form::get().find(key, &c)) return;
    string v = value;
    if (c->number()) { if (auto n = num::parse(v)) v = num::raw(*n); }
    else if (c->type == "date") { if (auto d = dates::parse(v)) v = dates::show(*d); }
    if (key == "co.cin" || key == "dec.id" || (starts(key, "sign.") && has(key, ".id"))) v = upper(v);
    if (v == f->get(key) && !f->unconfirmed.count(key)) return;
    f->unconfirmed.erase(key);
    f->set(key, v, "");
    touched();
}

int App::errorsIn(const string& section) const {
    int n = 0;
    for (const Issue& i : issues) if (i.error && i.section() && i.section()->id == section) n++;
    return n;
}

string App::sourceOf(const string& key) const {
    const Filing& f = filings[(size_t)current];
    auto s = f.sources.find(key);
    return s == f.sources.end() || s->second.empty() ? "" : "From " + s->second;
}

void App::setDark(bool dark) {
    useDark(dark);
    store.setOption("dark", dark ? "1" : "0");
    retheme();
    if (editor()) { string id = focus; commit(); end(); refresh(); focusOn(id); }
    refresh();
}

void App::pick(const string& widget, vector<Picker::Entry> entries, const string& now, double w, std::function<void(const string&)> chosen) {
    const Widget* from = find(widget);
    if (!from) return;
    Box b = onScreen(*from);
    POINT p = { (LONG)std::lround(b.x * scale), (LONG)std::lround(b.y * scale) };
    ClientToScreen(window, &p);
    picker = std::make_unique<Picker>();
    picker->pick = [this, chosen](const string& id) { guard([&] { chosen(id); }); };
    picker->show(window, { p.x, p.y, p.x + (LONG)(b.w * scale), p.y + (LONG)(b.h * scale) }, std::move(entries), now, std::max(w, b.w));
}

void App::openHelperNow(bool listen) {
    commit();
    helper = std::make_unique<Helper>();
    helper->show(window, *filing(), listen);
}

// ---- Layout

void App::layout() {
    const Look& k = look();
    double top = 54, left = page == Home ? 0 : 246;
    panes.resize(4);
    panes[0].box = { left, top, width() - left, height() - top };
    panes[1].box = { 0, 0, width(), top };
    panes[1].back = k.panel;
    panes[1].edgeBottom = true;
    panes[2].box = { 0, top, left, height() - top };
    panes[2].back = k.side;
    panes[2].edgeRight = true;
    panes[3].box = { left, height(), width() - left, 0 };
    switch (page) {
    case Home: home(); break;
    case Import: importPage(); break;
    case Part: section(); break;
    case Check: checkPage(); break;
    case Out: outPage(); break;
    case Cells: cellsPage(); break;
    }
    topBar();
    if (page != Home) side();
}

void App::bottom(double h) {
    panes[3].box = { panes[0].box.x, height() - h, panes[0].box.w, h };
    panes[3].back = look().panel;
    panes[3].edgeTop = true;
    panes[0].box.h -= h;
}

void App::topBar() {
    const Look& k = look();
    double right = width() - 16;
    string shade = k.dark ? "Light" : "Dark";
    double w = size(shade, Type::Body).w + 28;
    button(1, right - w, 10, "dark", shade, Widget::Quiet, [this] { setDark(!look().dark); });
    right -= w + 8;
    if (page == Home) { label(1, 24, 17, 300, "AOC-4 Filler", Type::Heading, k.accent, false); return; }
    Filing& f = *filing();
    double x = 12;
    x += button(1, x, 10, "home", "All companies", Widget::Normal, [this] { goHome(); }) + 16;
    Widget s;
    s.kind = Widget::Select; s.pane = 1; s.id = "status"; s.text = f.status; s.box = { right - 120, 10, 120, 34 };
    s.click = [this] {
        vector<Picker::Entry> list;
        for (const string& t : Filing::statuses()) list.push_back({ t, t, "" });
        pick("status", list, filing()->status, 140, [this](const string& to) {
            filing()->status = to;
            touched();
            int open = (int)std::count_if(issues.begin(), issues.end(), [](const Issue& i) { return i.error; });
            if (to != "Draft" && open) say(std::to_string(open) + (open == 1 ? " point is" : " points are") + " still open. They are listed under Check.");
        });
    };
    right -= 128;
    if (before) {
        double u = size("Undo import", Type::Body).w + 28;
        button(1, right - u, 10, "undo", "Undo import", Widget::Normal, [this] { *filing() = *before; before.reset(); touched(); say("The last import was taken back."); });
        right -= u + 8;
    }
    add(s);
    label(1, x, 9, std::max(50.0, right - x - 8), f.get("co.name").empty() ? "New filing" : f.company(), Type::Bold, 0, false);
    label(1, x, 28, std::max(50.0, right - x - 8), f.year(), Type::Small, k.soft, false);
}

void App::side() {
    const Look& k = look();
    double y = 12;
    auto item = [&](const string& id, const string& text, bool on, int errors, bool done, std::function<void()> click) {
        Widget w;
        w.kind = Widget::Area; w.pane = 2; w.id = id; w.text = text; w.box = { 10, y, 226, 32 }; w.on = on; w.click = std::move(click);
        w.paint = [this, errors, done](Canvas& c, const Widget& w, bool over) {
            const Look& k = look();
            Box b = onScreen(w);
            if (w.on || over) c.fill(b, w.on ? k.accentSoft : k.hover, 6);
            c.text({ b.x + 12, b.y, b.w - 44, b.h }, w.text, w.on ? Type::Bold : Type::Body, w.on ? k.accent : k.text);
            if (errors) c.text({ b.r() - 44, b.y, 34, b.h }, std::to_string(errors), Type::SmallBold, k.bad, Align::Right);
            else if (done) c.path({ { b.r() - 22, b.y + 16.5 }, { b.r() - 18.5, b.y + 20 }, { b.r() - 12, b.y + 12 } }, k.good, 1.8);
        };
        add(w);
        y += 34;
    };
    Filing& f = *filing();
    item("p:import", "Import figures", page == Import, 0, false, [this] { go(Import); });
    y += 8;
    y += label(2, 22, y, 190, "Form", Type::SmallBold, k.soft) + 6;
    std::set<string> started;
    for (auto& v : f.values) if (!v.second.empty()) if (const Row* r = Form::get().find(v.first)) started.insert(r->section->id);
    int all = 0;
    for (auto& s : Form::get().sections) {
        string id = s->id;
        int n = errorsIn(id);
        all += n;
        item("s:" + id, s->title, page == Part && part == id, started.empty() ? 0 : n, started.count(id) && !n, [this, id] { go(Part, id); });
    }
    y += 8;
    y += label(2, 22, y, 190, "Finish", Type::SmallBold, k.soft) + 6;
    item("p:check", "Check", page == Check, started.empty() ? 0 : all, !started.empty() && !all, [this] { go(Check); });
    item("p:out", "Create the form", page == Out || page == Cells, 0, false, [this] { go(Out); });
}

void App::home() {
    const Look& k = look();
    double w = std::min(1000.0, panes[0].box.w - 64), x = (panes[0].box.w - w) / 2, y = 30;
    std::map<string, int> count;
    for (const Filing& f : filings) count[f.status]++;
    label(0, x, y, w - 420, "Companies", Type::Title);
    double r = x + w;
    double nw = size("New filing", Type::Bold).w + 28;
    button(0, r - nw, y, "new", "New filing", Widget::Primary, [this] { newFiling(); });
    r -= nw + 8;
    double rw = size("Restore", Type::Body).w + 28, bw = size("Back up", Type::Body).w + 28;
    button(0, r - rw, y, "restore", "Restore", Widget::Normal, [this] {
        auto files = askOpen(window, "Restore a backup", "Backup|*.zip", false);
        if (files.empty()) return;
        int n = store.restore(files[0]);
        filings = store.all();
        summaries.clear();
        refresh();
        say(n == 0 ? "Nothing in this backup is newer than what is here." : std::to_string(n) + (n == 1 ? " filing" : " filings") + " restored.");
    });
    r -= rw + 8;
    button(0, r - bw, y, "backup", "Back up", Widget::Normal, [this] {
        SYSTEMTIME t;
        GetLocalTime(&t);
        char name[60];
        snprintf(name, sizeof name, "AOC-4 backup %04d-%02d-%02d.zip", t.wYear, t.wMonth, t.wDay);
        string path = askSave(window, "Back up all companies", name, "Backup|*.zip");
        if (path.empty()) return;
        store.backup(path);
        say("All companies are saved in " + baseName(path) + ".", false, "Show", [path] { showInFolder(path); });
    }, !filings.empty());
    y += 62;

    Widget drop;
    drop.kind = Widget::Area; drop.id = "drop"; drop.box = { x, y, w, filings.empty() ? 190.0 : 92.0 };
    drop.click = [this] { auto files = askOpen(window, "Choose accounts, a Tally export or last year's AOC-4", string("Accounts|") + importTypes, true); if (!files.empty()) takeFiles(files); };
    drop.paint = [this](Canvas& c, const Widget& d, bool over) {
        const Look& k = look();
        Box b = onScreen(d);
        c.fill(b, over ? k.accentSoft : k.panel, 10);
        c.frame(b, over ? k.accent : k.soft, 10, 1, true);
        double m = b.y + b.h / 2;
        c.text({ b.x + 20, m - 24, b.w - 40, 24 }, "Drop accounts here to start a filing", Type::Heading, k.text, Align::Center);
        c.text({ b.x + 20, m + 4, b.w - 40, 20 }, "Balance sheet, trial balance, Tally export or last year's AOC-4. Click to choose files.", Type::Body, k.soft, Align::Center);
    };
    add(drop);
    y += drop.box.h + 24;
    if (filings.empty()) { label(0, x, y, w, "Everything stays on this computer. The program does not need the internet and never logs in, signs, pays or submits.", Type::Small, k.soft, true, Align::Center); return; }

    Widget s;
    s.kind = Widget::Field; s.id = "search"; s.box = { x, y, 280, 34 }; s.text = searched; s.hint = "Search company or CIN";
    s.change = [this](const string& t) { searched = t; refresh(); };
    add(s);
    double tx = x + 296;
    for (const string& status : { string(), string("Draft"), string("Ready"), string("Uploaded"), string("Filed") }) {
        string text = (status.empty() ? "All" : status) + "  " + std::to_string(status.empty() ? (int)filings.size() : count[status]);
        double bw2 = size(text, Type::Bold).w + 24;
        button(0, tx, y, "only:" + status, text, Widget::Quiet, [this, status] { only = status; refresh(); }, true, bw2);
        widgets.back().on = only == status;
        tx += bw2 + 4;
    }
    y += 50;
    vector<const Filing*> list;
    for (const Filing& f : filings) if ((only.empty() || f.status == only) && (searched.empty() || has(lower(f.company() + " " + f.get("co.cin") + " " + f.year()), lower(searched)))) list.push_back(&f);
    std::sort(list.begin(), list.end(), [](const Filing* a, const Filing* b) { return a->updated > b->updated; });
    if (list.empty()) { label(0, x, y + 10, w, "No filing matches.", Type::Body, k.soft); return; }
    Date today = dates::today();
    for (const Filing* f : list) {
        auto known = summaries.find(f->id);
        if (known == summaries.end()) {
            auto found = check::run(*f);
            string why;
            auto due = check::dueDate(*f, why);
            known = summaries.emplace(f->id, std::make_pair((int)std::count_if(found.begin(), found.end(), [](const Issue& i) { return i.error; }), due ? dates::show(*due) : "")).first;
        }
        int errors = known->second.first;
        string due = known->second.second, id = f->id, status = f->status, line = f->year() + (f->get("co.cin").empty() ? "" : "   " + f->get("co.cin"));
        bool open = status == "Draft" || status == "Ready", late = false;
        if (auto d = dates::parse(due)) late = open && *d < today;
        string info = !open ? (f->srn.empty() ? "" : "SRN " + f->srn) : due.empty() ? "" : (late ? "Was due " : "Due ") + due;
        Widget c;
        c.kind = Widget::Area; c.id = "f:" + id; c.text = f->company(); c.box = { x, y, w, 62 };
        c.click = [this, id] { openFiling(id); };
        c.paint = [=, this](Canvas& cv, const Widget& d, bool over) {
            const Look& k = look();
            Box b = onScreen(d);
            cv.fill(b, over ? k.hover : k.panel, 8);
            cv.frame(b, over ? k.accent : k.line, 8);
            cv.text({ b.x + 18, b.y + 11, b.w - 420, 20 }, d.text, Type::Bold, k.text);
            cv.text({ b.x + 18, b.y + 33, b.w - 420, 18 }, line, Type::Small, k.soft);
            cv.text({ b.r() - 400, b.y, 150, b.h }, info, Type::Body, late ? k.bad : k.soft);
            if (open) cv.text({ b.r() - 240, b.y, 110, b.h }, errors ? std::to_string(errors) + " to complete" : "Complete", Type::Body, errors ? k.soft : k.good);
            Color ink = status == "Filed" ? k.good : status == "Draft" ? k.soft : status == "Ready" ? k.accent : k.warn, back = status == "Filed" ? k.goodSoft : status == "Draft" ? k.hover : status == "Ready" ? k.accentSoft : k.warnSoft;
            Box pill = { b.r() - 106, b.y + 18, 88, 26 };
            cv.fill(pill, back, 13);
            cv.text(pill, status, Type::SmallBold, ink, Align::Center);
        };
        add(c);
        y += 70;
    }
    label(0, x, y + 8, w, "Saved in " + store.root, Type::Small, k.soft);
    panes[0].content = y + 50;
}

void App::overlay(Canvas& c) {
    const Look& k = look();
    if (!savedAt.empty() && page != Home && panes[2].content + 30 < panes[2].box.h) c.text({ 22, height() - 30, 190, 20 }, dirty ? "Saving…" : savedAt, Type::Small, k.soft);
}

// ---- Messages

void App::focusMoved() {
    if (page != Part || !filing()) return;
    string now;
    if (const Row* r = Form::get().find(focus)) {
        now = sourceOf(focus);
        if (now.empty() && r->automatic) now = "MCA's website fills this by itself.";
        if (now.empty() && r->entry) now = "";
    }
    if (now != note) { note = now; refresh(); }
}

bool App::key(WPARAM code, bool ctrl, bool shift) {
    if (ctrl && code == 'S') { commit(); saveNow(); say("Everything is saved."); return true; }
    if (ctrl && code == 'O') { if (page == Home) { if (const Widget* w = find("drop")) { auto click = w->click; guard(click); } } else { go(Import); if (const Widget* w = find("choose")) { auto click = w->click; guard(click); } } return true; }
    if (ctrl && code == 'F' && page == Home) { focusOn("search"); return true; }
    if (ctrl && code == 'V' && !editor() && (page == Import || page == Home)) { guard([&] { readClipboard(); }); return true; }
    if (ctrl && (code == VK_NEXT || code == VK_PRIOR) && page == Part) {
        auto& all = Form::get().sections;
        for (size_t i = 0; i < all.size(); i++) if (all[i]->id == part) { size_t to = code == VK_NEXT ? i + 1 : i - 1; if (to < all.size()) go(Part, all[to]->id); break; }
        return true;
    }
    if (code == VK_ESCAPE && page == Cells) { go(Out); return true; }
    if (code == 'F' && ctrl) return true;
    return Surface::key(code, ctrl, shift);
}

void App::takeFiles(const vector<string>& paths) {
    vector<string> good;
    for (const string& p : paths) if (canImport(p)) good.push_back(p);
    if (page != Home && paths.size() == 1 && extension(paths[0]) == ".zip") { say("Backups are restored on the first page.", true); return; }
    if (good.empty()) { say(paths.empty() ? "Nothing was dropped." : baseName(paths[0]) + " is a kind of file that cannot be read. Use Excel, PDF, Word, CSV, HTML, XML, JSON or a picture.", true); return; }
    if (current < 0) newFiling(); else if (page != Import) go(Import);
    readFiles(good);
}

LRESULT App::handle(UINT m, WPARAM w, LPARAM l) {
    switch (m) {
    case WM_DROPFILES: {
        HDROP drop = (HDROP)w;
        vector<string> files;
        for (UINT i = 0, n = DragQueryFileW(drop, 0xFFFFFFFF, nullptr, 0); i < n; i++) { std::wstring p(DragQueryFileW(drop, i, nullptr, 0) + 1, 0); DragQueryFileW(drop, i, &p[0], (UINT)p.size()); files.push_back(narrow(p.c_str())); }
        DragFinish(drop);
        SetForegroundWindow(window);
        guard([&] { commit(); takeFiles(files); });
        return 0;
    }
    case WM_COPYDATA: {          // files opened with the program while it is running
        auto* d = (COPYDATASTRUCT*)l;
        if (d->dwData != 0xA0C4) break;
        vector<string> files = split(string((const char*)d->lpData, d->cbData), '\n');
        files.erase(std::remove(files.begin(), files.end(), string()), files.end());
        if (IsIconic(window)) ShowWindow(window, SW_RESTORE);
        SetForegroundWindow(window);
        if (!files.empty()) guard([&] { commit(); takeFiles(files); });
        return TRUE;
    }
    case WM_APP + 1: picker.reset(); return 0;
    case WM_APP + 4: helper.reset(); return 0;
    case WM_APP + 2: {           // a file has been read
        std::unique_ptr<Loaded> one((Loaded*)l);
        if (!job || job.get() != (Job*)w || !filing()) return 0;
        // Choices that were made for this company's ledgers before are used again.
        if (one->error.empty()) {
            auto known = store.ledgers(*filing());
            for (Found& r : one->set.rows) if (one->set.ledgers) { auto k = known.find(r.label); if (k != known.end()) { r.target = k->second; r.hint = "As last time"; } }
            for (Fact& x : one->set.facts) { string now = filing()->get(x.key); if (!now.empty() && now != x.value) x.use = false; }
        }
        loaded.push_back(std::move(*one));
        vector<FoundSet> sets;
        for (Loaded& i : loaded) sets.push_back(std::move(i.set));
        withoutRepeats(sets);
        for (size_t i = 0; i < loaded.size(); i++) loaded[i].set = std::move(sets[i]);
        if (--job->left <= 0) job.reset();
        refresh();
        return 0;
    }
    case WM_APP + 3: {           // progress of a scan
        std::unique_ptr<string> text((string*)l);
        if (job && job.get() == (Job*)w) { job->what = *text; refresh(); }
        return 0;
    }
    case WM_APP + 5: { std::unique_ptr<string> name((string*)l); tally = *name; if (page == Import) refresh(); return 0; }
    case WM_TIMER: if (w == 2) { guard([&] { saveNow(); }); return 0; } break;
    case WM_GETMINMAXINFO: ((MINMAXINFO*)l)->ptMinTrackSize = { (LONG)(900 * scale), (LONG)(560 * scale) }; return 0;
    case WM_QUERYENDSESSION: commit(); guard([&] { saveNow(); }); return TRUE;
    case WM_CLOSE:
        commit();
        if (!guard([&] { saveNow(); }) && MessageBoxW(window, L"The last changes could not be saved. Close anyway?", L"AOC-4 Filler", MB_YESNO | MB_ICONWARNING | MB_DEFBUTTON2) != IDYES) return 0;
        if (job) job->stop = true;
        helper.reset();
        DestroyWindow(window);
        return 0;
    case WM_DESTROY: PostQuitMessage(0); return 0;
    }
    return Surface::handle(m, w, l);
}

} // namespace aoc::ui
