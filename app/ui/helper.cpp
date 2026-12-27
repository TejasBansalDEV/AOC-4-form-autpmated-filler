#include "app.h"

#include <algorithm>
#include <cmath>

namespace aoc::ui {

bool Helper::show(HWND owner, const Filing& f, bool listen) {
    every = forWebsite(f);
    items = every;
    RECT area;
    SystemParametersInfoW(SPI_GETWORKAREA, 0, &area, 0);
    if (!open(L"Website helper", WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_THICKFRAME, WS_EX_TOPMOST | WS_EX_TOOLWINDOW, area.left, area.top, 10, 10, owner)) return false;
    int w = (int)std::lround(450 * scale), h = (int)std::lround(330 * scale);
    SetWindowPos(window, HWND_TOPMOST, area.right - w - 20, area.bottom - h - 20, w, h, 0);
    if (listen && (!RegisterHotKey(window, 1, 0, VK_F8) | !RegisterHotKey(window, 2, 0, VK_F7))) last = "Another program uses F7 or F8. Use the buttons.";
    refresh();
    ShowWindow(window, SW_SHOW);
    return true;
}

void Helper::layout() {
    const Look& k = look();
    double w = width() - 32, foot = 96;
    panes.push_back({ { 0, 0, width(), height() - foot }, k.panel, 0, 0, false, false, false });
    panes.push_back({ { 0, height() - foot, width(), foot }, k.back, 0, 0, false, true, false });
    double y = 14;
    y += label(0, 16, y, w, "Click a field on the website, then press F8 to type this value. F7 goes back. The first F8 in a window only asks you to confirm it.", Type::Small, k.soft) + 12;
    if (items.empty()) { label(0, 16, y, w, "Nothing has been entered yet.", Type::Bold); return; }
    const WebItem& i = items[(size_t)at];
    y += label(0, 16, y, w, i.section, Type::SmallBold, k.accent) + 2;
    y += label(0, 16, y, w, i.label, Type::Body) + 8;
    y += label(0, 16, y, w, i.value, Type::Heading) + 6;
    if (i.total) y += label(0, 16, y, w, "The website adds this up by itself. Only compare it.", Type::Small, k.warn) + 6;
    if (!last.empty()) label(0, 16, y, w, last, Type::Small, k.soft);
    double x = 16;
    x += button(1, x, 10, "next", "Copy and next", Widget::Primary, [this] { copyText(window, items[(size_t)at].value); done("Copied"); }) + 8;
    x += button(1, x, 10, "back", "Back", Widget::Normal, [this] { move(-1); }) + 8;
    x += button(1, x, 10, "skip", "Skip", Widget::Normal, [this] { move(1); }) + 8;
    button(1, x, 10, "find", std::to_string(at + 1) + " of " + std::to_string(items.size()), Widget::Quiet, [this] {
        vector<Picker::Entry> list;
        for (size_t n = 0; n < items.size(); n++) list.push_back({ std::to_string(n), items[n].label + ": " + items[n].value, items[n].section });
        const Widget* w = find("find");
        RECT r;
        GetWindowRect(window, &r);
        Box b = onScreen(*w);
        POINT p = { 0, (LONG)(b.y * scale) };
        ClientToScreen(window, &p);
        RECT under = { r.left, p.y, r.right, p.y + (LONG)(b.h * scale) };
        picker = std::make_unique<Picker>();
        picker->pick = [this](const string& id) { at = atoi(id.c_str()); last.clear(); refresh(); };
        picker->show(window, under, list, std::to_string(at), 430);
    });
    auto check = [&](double cx, const string& id, const string& text, bool& value, bool again) {
        Widget c;
        c.kind = Widget::Check; c.pane = 1; c.id = id; c.text = text; c.on = value; c.type = Type::Small;
        c.box = { cx, 56, size(text, Type::Small).w + 28, 28 };
        c.click = [this, &value, again] { value = !value; if (again) choose(); refresh(); };
        add(c);
        return c.box.w;
    };
    double used = check(16, "tab", "Press Tab after typing", tab, false);
    check(16 + used + 20, "zeros", "Leave out zeros", noZeros, true);
}

void Helper::choose() {
    string now = items.empty() ? "" : items[(size_t)at].key;
    items.clear();
    for (const WebItem& i : every) if (!noZeros || i.value != "0") items.push_back(i);
    at = 0;
    for (size_t i = 0; i < items.size(); i++) if (items[i].key == now) at = (int)i;
}

bool Helper::mayType(HWND front) {
    if (!front) return false;
    bool same = front == into;
    into = front;
    return same;
}

void Helper::move(int by) {
    last.clear();
    if (!items.empty()) at = std::max(0, std::min((int)items.size() - 1, at + by));
    refresh();
}

void Helper::done(const string& what) {
    string was = items[(size_t)at].label;
    bool end = at == (int)items.size() - 1;
    move(1);
    last = what + ": " + was + (end ? ". That was the last value." : "");
    refresh();
}

LRESULT Helper::handle(UINT m, WPARAM w, LPARAM l) {
    if (m == WM_HOTKEY) {
        if (w == 2) { move(-1); return 0; }
        HWND front = GetForegroundWindow();
        if (front == window) last = "Click a field on the website first.";
        else if (!mayType(front)) { wchar_t title[120] = L""; GetWindowTextW(front, title, 120); last = "Press F8 again to type into: " + (*title ? narrow(title) : string("this window")); }
        else if (!items.empty()) { if (guard([&] { typeKeys(items[(size_t)at].value, tab); })) done("Typed"); return 0; }
        refresh();
        return 0;
    }
    if (m == WM_APP + 1) { picker.reset(); return 0; }
    if (m == WM_GETMINMAXINFO) { ((MINMAXINFO*)l)->ptMinTrackSize = { (LONG)(400 * scale), (LONG)(280 * scale) }; return 0; }
    if (m == WM_CLOSE) { UnregisterHotKey(window, 1); UnregisterHotKey(window, 2); ShowWindow(window, SW_HIDE); PostMessageW(GetWindow(window, GW_OWNER), WM_APP + 4, 0, 0); return 0; }
    return Surface::handle(m, w, l);
}

} // namespace aoc::ui
