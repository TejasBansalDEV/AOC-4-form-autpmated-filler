// Opens the real windows, clicks and types in them, and looks at what lands in the filing. Pictures of the pages go to the folder.
#include "sample.h"
#include "../ui/app.h"
#include "crash.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <objbase.h>

using namespace aoc::ui;

static int passed, failed;
static string work;
static App* app;

static void yes(bool ok, const string& what) { if (ok) passed++; else { failed++; printf("  FAIL %s\n", what.c_str()); fflush(stdout); } }
static void is(const string& got, const string& want, const string& what) { yes(got == want, what + "\n    expected: " + want + "\n    actual:   " + got); }

static void pump(int ms = 0) {
    DWORD end = GetTickCount() + (DWORD)ms;
    MSG m;
    do { while (PeekMessageW(&m, nullptr, 0, 0, PM_REMOVE)) { TranslateMessage(&m); DispatchMessageW(&m); } if (ms) Sleep(5); } while ((int)(end - GetTickCount()) > 0);
}
static bool until(const std::function<bool()>& f, int ms = 20000) { for (int t = 0; t < ms; t += 20) { pump(20); if (f()) return true; } return false; }

static void shot(const Surface& s, const string& name) {
    RECT r;
    GetClientRect(s.window, &r);
    BITMAPINFO info{};
    info.bmiHeader = { sizeof(BITMAPINFOHEADER), r.right, r.bottom, 1, 32, BI_RGB, 0, 0, 0, 0, 0 };
    void* bits = nullptr;
    HDC dc = CreateCompatibleDC(nullptr);
    HBITMAP bitmap = CreateDIBSection(dc, &info, DIB_RGB_COLORS, &bits, nullptr, 0);
    HGDIOBJ old = SelectObject(dc, bitmap);
    SendMessageW(s.window, WM_PRINTCLIENT, (WPARAM)dc, PRF_CLIENT);
    if (s.editor()) {
        RECT e;
        GetWindowRect(s.editor(), &e);
        MapWindowPoints(nullptr, s.window, (POINT*)&e, 2);
        SetViewportOrgEx(dc, e.left, e.top, nullptr);
        SendMessageW(s.editor(), WM_PRINT, (WPARAM)dc, PRF_CLIENT | PRF_ERASEBKGND);
        SetViewportOrgEx(dc, 0, 0, nullptr);
    }
    GdiFlush();
    BITMAPFILEHEADER f = { 0x4D42, (DWORD)(54 + r.right * r.bottom * 4), 0, 0, 54 };
    string out((const char*)&f, sizeof f);
    out.append((const char*)&info.bmiHeader, 40);
    out.append((const char*)bits, (size_t)(r.right * r.bottom * 4));
    writeFile(joinPath(work, name + ".bmp"), out);
    SelectObject(dc, old);
    DeleteObject(bitmap);
    DeleteDC(dc);
}

/// Clicks where a person would, at part of the width of the thing.
static bool click(Surface& s, const string& id, double part = 0.5) {
    const Widget* w = s.find(id);
    if (!w) { yes(false, "there is something to click: " + id); return false; }
    for (int i = 0; i < 200; i++) {          // turn the wheel until it is on the screen
        Box b = s.onScreen(*s.find(id));
        double floor = s.find("use") || s.find("fill") ? 70 : 40;
        if (s.find(id)->pane != 0 || (b.y > 60 && b.b() < s.height() - floor)) break;
        POINT p = { (LONG)(s.width() * 0.6 * s.scale), (LONG)(s.height() * 0.5 * s.scale) };
        ClientToScreen(s.window, &p);
        SendMessageW(s.window, WM_MOUSEWHEEL, MAKEWPARAM(0, b.y > 60 ? -120 : 120), MAKELPARAM(p.x, p.y));
    }
    Box b = s.onScreen(*s.find(id));
    LPARAM at = MAKELPARAM((int)((b.x + b.w * part) * s.scale), (int)((b.y + std::min(b.h / 2, 17.0)) * s.scale));
    SendMessageW(s.window, WM_MOUSEMOVE, 0, at);
    SendMessageW(s.window, WM_LBUTTONDOWN, MK_LBUTTON, at);
    SendMessageW(s.window, WM_LBUTTONUP, 0, at);
    pump(10);
    return true;
}
static void type(Surface& s, const string& text) {
    if (!s.editor()) { yes(false, "a field is open for typing " + text); return; }
    SendMessageW(s.editor(), EM_SETSEL, 0, -1);
    for (wchar_t c : wide(text)) SendMessageW(s.editor(), WM_CHAR, c, 1);
}
static void press(Surface& s, WPARAM key) { SendMessageW(s.editor() ? s.editor() : s.window, WM_KEYDOWN, key, 1); pump(10); }
static void choose(Surface& s, const string& id, const string& text) {
    click(s, id);
    Picker* p = app->openPicker();
    if (!p) { yes(false, "a list opens for " + id); return; }
    if (p->editor()) { shot(*p, "20-list"); type(*p, text); pump(10); }
    int n = -1;
    for (int i = 0; i < p->count(); i++) if (const Widget* w = p->find("e" + std::to_string(i))) if (n < 0 && w->text == text) n = i;
    yes(n >= 0, "the list of " + id + " has " + text);
    if (n >= 0) p->choose(n);
    pump(20);
}
/// Answers a question: buttons side by side where there is room, else a list.
static void answer(Surface& s, const string& id, const string& text) {
    const Widget* w = s.find(id);
    if (!w || w->kind != Widget::Choice) { choose(s, id, text); return; }
    size_t n = w->options.size(), k = 0;
    while (k < n && w->options[k] != text) k++;
    yes(k < n, id + " offers " + text);
    click(s, id, ((double)k + 0.5) / (double)n);
}
static string get(const string& key) { return app->filing() ? app->filing()->get(key) : "no filing"; }

static void run() {
    string data = joinPath(work, "data");
    for (const char* folder : { "filings", "ledgers", "templates", "deleted" }) if (folderExists(joinPath(data, folder))) for (const string& f : filesIn(joinPath(data, folder), ".json")) removeFile(joinPath(joinPath(data, folder), f));
    app = new App(data);
    yes(app->start(), "the window opens");
    app->setDark(false);
    pump(100);
    wchar_t title[60];
    GetWindowTextW(app->window, title, 60);
    is(narrow(title), "AOC-4 Filler", "title");
    shot(*app, "01-empty");

    // A new filing from accounts and a trial balance dropped together
    string accounts = joinPath(work, "accounts.xlsx");
    writeFile(accounts, workbook({ { "BS", Accounts } }));
    click(*app, "new");
    shot(*app, "02-import");
    app->readFiles({ accounts, joinPath(work, "missing.pdf") });
    yes(until([] { return !app->busy(); }), "files are read");
    is(std::to_string(app->found().size()), "2", "both files are listed");
    yes(app->found().size() == 2 && !app->found()[1].error.empty(), "a file that cannot be read says so");
    shot(*app, "03-found");
    // One figure goes somewhere else, and back
    size_t row = 0;
    for (size_t i = 0; i < app->found()[0].set.rows.size(); i++) if (app->found()[0].set.rows[i].target == "bs.inventory") row = i;
    choose(*app, "to:0:" + std::to_string(row), "Other current assets");
    is(app->found()[0].set.rows[row].target, "bs.other_ca", "a line can go to another head");
    choose(*app, "to:0:" + std::to_string(row), "Inventories");
    click(*app, "use");
    is(get("bs.cash.cy") + "/" + get("bs.cash.py") + "/" + get("co.name"), "250000/140000/Sample Widgets Private Limited", "figures are in the form");
    shot(*app, "04-check");

    // Typing
    click(*app, "s:company");
    click(*app, "co.cin", 0.3);
    type(*app, "u62010dl2018ptc123456");
    press(*app, VK_TAB);
    is(get("co.cin"), "U62010DL2018PTC123456", "typed text, in capitals");
    is(app->focused(), "co.auth_capital", "Tab goes on");
    type(*app, "10,00,000");
    press(*app, VK_RETURN);
    is(get("co.auth_capital"), "1000000", "an amount with commas");
    shot(*app, "05-company");
    click(*app, "bd.date", 0.3);
    type(*app, "1-9-2026");
    press(*app, VK_RETURN);
    is(get("bd.date"), "01/09/2026", "a date written another way");
    choose(*app, "bd.nature", "Adopted Financial statements");
    is(get("bd.nature"), "Adopted Financial statements", "a long choice comes from a list");
    answer(*app, "bd.adjourned", "No");
    is(get("bd.adjourned"), "No", "the answer that is clicked is kept");
    click(*app, "s:people");
    click(*app, "sign.1.id", 0.3);
    type(*app, "01234567");
    press(*app, VK_TAB);
    type(*app, "Asha Example");
    click(*app, "s:bs");
    is(get("sign.1.id") + get("sign.1.name"), "01234567Asha Example", "a click elsewhere keeps what was typed");
    shot(*app, "06-balance");
    click(*app, "bs.cash.cy", 0.7);
    type(*app, "250001");
    press(*app, VK_DOWN);
    is(get("bs.cash.cy"), "250001", "the arrow key keeps the figure");
    yes(std::any_of(app->points().begin(), app->points().end(), [](const Issue& i) { return has(i.text, "does not balance"); }), "the check runs while typing");
    app->setValue("bs.cash.cy", "250000");
    click(*app, "bs.cash.cy", 0.7);
    type(*app, "9");
    press(*app, VK_ESCAPE);
    press(*app, VK_TAB);
    is(get("bs.cash.cy"), "250000", "Esc takes typing back");

    // Every page opens, wide and narrow
    for (auto& s : Form::get().sections) { app->go(App::Part, s->id); pump(); if (s->id == "capital" || s->id == "pl" || s->id == "misc" || s->id == "other") shot(*app, "07-" + s->id); }
    SetWindowPos(app->window, nullptr, 0, 0, (int)(900 * app->scale), (int)(600 * app->scale), SWP_NOMOVE | SWP_NOZORDER);
    app->go(App::Part, "bs");
    click(*app, "reasons");
    shot(*app, "08-narrow");
    SetWindowPos(app->window, nullptr, 0, 0, (int)(1240 * app->scale), (int)(840 * app->scale), SWP_NOMOVE | SWP_NOZORDER);

    // Check leads to the field
    click(*app, "p:check");
    size_t point = 0;
    for (size_t i = 0; i < app->points().size(); i++) if (app->points()[i].key == "co.email" || app->points()[i].key == "agm.held") point = i;
    string key = app->points().empty() ? "" : app->points()[point].key;
    click(*app, "i:" + std::to_string(point));
    is(app->focused(), key, "a point leads to its field");
    click(*app, "p:check");
    int empty = (int)app->filing()->emptyAmounts().size();
    yes(empty > 50, "there are empty amounts");
    click(*app, "zeros");
    is(std::to_string(app->filing()->emptyAmounts().size()), "0", "empty amounts hold 0");

    // A complete filing
    Filing f = sample();
    for (auto& v : f.values) app->filing()->set(v.first, v.second);
    app->setValue("co.email", "accounts@samplewidgets.example");
    click(*app, "p:check");
    is(std::to_string(std::count_if(app->points().begin(), app->points().end(), [](const Issue& i) { return i.error; })), "0", "a complete filing has nothing open");
    shot(*app, "09-complete");
    click(*app, "p:out");
    shot(*app, "10-output");
    app->savePdf(joinPath(work, "form.pdf"), false);
    app->savePdf(joinPath(work, "form 2015.pdf"), true);
    app->saveValues(joinPath(work, "values.xlsx"));
    yes(starts(readFile(joinPath(work, "form.pdf")), "%PDF") && readFile(joinPath(work, "form 2015.pdf")).size() > 400000, "both forms are saved");
    SendMessageW(app->window, WM_KEYDOWN, VK_NEXT, 1);
    pump(20);
    shot(*app, "11-preview");

    // MCA's Excel file
    Table rows = { { "Form AOC-4" }, { "Particulars", "Current reporting period", "Previous reporting period" } };
    for (const Row* r : Form::get().section("bs")->rows) rows.push_back({ r->label });
    writeFile(joinPath(work, "blank.xlsx"), workbook({ { "AOC-4", rows } }));
    app->openTemplate(joinPath(work, "blank.xlsx"));
    pump(20);
    shot(*app, "12-cells");
    app->fillTemplate(joinPath(work, "filled.xlsx"));
    Book filled = Book::read(readFile(joinPath(work, "filled.xlsx")), "filled.xlsx");
    yes(std::any_of(filled.sheets[0].cells.begin(), filled.sheets[0].cells.end(), [](auto& c) { return c.second.number == num::parse("465321"); }), "MCA's Excel file is filled");

    // The helper over the browser
    app->go(App::Out);
    app->openHelperNow(false);
    pump(50);
    Helper* h = app->openHelper();
    HWND other = GetDesktopWindow();
    yes(h && !h->mayType(other) && h->mayType(other), "the first F8 only names the window");
    if (h) { yes(h->count() > 200, "the helper has all values"); h->move(1); is(std::to_string(h->position()), "1", "Skip goes on"); shot(*h, "13-helper"); }

    // Dark, saved, closed and opened again
    click(*app, "dark");
    app->go(App::Part, "bs");
    shot(*app, "14-dark");
    string name = get("co.name");
    app->setValue("co.members", "7");
    app->goHome();
    pump(50);
    shot(*app, "15-home");
    is(std::to_string(app->filingCount()), "1", "one filing");
    SendMessageW(app->window, WM_CLOSE, 0, 0);
    pump(50);
    yes(!app->window, "the window closes");
    delete app;
    app = new App(data);
    yes(app->start(false), "it opens again");
    is(std::to_string(app->filingCount()), "1", "the filing is still there");
    app->openFiling(sample().id);
    if (!app->filing()) for (const string& p : filesIn(joinPath(data, "filings"), ".json")) app->openFiling(replaceAll(baseName(p), ".json", ""));
    is(get("co.members") + get("co.name"), "7" + name, "everything was saved");

    // Last year's form starts this year's filing.
    app->goHome();
    app->newFiling();
    app->readFiles({ joinPath(work, "form.pdf") });
    yes(until([] { return !app->busy(); }), "the form is read");
    app->setDark(false);
    shot(*app, "16-filed");
    app->useFigures(true);
    is(get("fy.to") + " " + get("bs.cash.py") + " " + get("bs.cash.cy"), "31/03/2027 250000 ", "last year's form gives last year's figures");
    delete app;
}

int main(int argc, char** argv) {
    work = argc > 1 ? argv[1] : "obj/ui";
    makeFolder(work);
    tellCrashes();
    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    startDrawing();
    try { run(); }
    catch (const std::exception& e) { failed++; printf("  FAIL %s\n", e.what()); }
    printf("%d checks of the windows passed, %d failed\n", passed, failed);
    fflush(stdout);
    ExitProcess(failed ? 1 : 0);
}
