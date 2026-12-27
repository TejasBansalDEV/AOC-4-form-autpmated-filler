#include "app.h"

#include <algorithm>
#include <cmath>

namespace aoc::ui {

static const double Line = 30;

bool Picker::show(HWND owner, RECT under, vector<Entry> list, const string& current, double w) {
    parent = owner;
    entries = std::move(list);
    now = current;
    MONITORINFO m{};
    m.cbSize = sizeof m;
    GetMonitorInfoW(MonitorFromRect(&under, MONITOR_DEFAULTTONEAREST), &m);
    if (!open(L"", WS_POPUP | WS_CLIPCHILDREN, WS_EX_TOOLWINDOW, under.left, under.bottom + 2, 10, 10, owner)) return false;
    std::set<string> groups;
    for (const Entry& e : entries) groups.insert(e.group);
    double rows = (double)entries.size() + (double)(groups.size() > 1 ? groups.size() : 0), h = std::min(440.0, rows * Line + 10 + (entries.size() > 12 ? 48 : 0));
    int pw = (int)std::lround(w * scale), ph = (int)std::lround(h * scale), x = std::max((int)m.rcWork.left, std::min((int)under.left, (int)m.rcWork.right - pw)), y = under.bottom + 2;
    if (y + ph > m.rcWork.bottom) y = under.top - ph - 2 >= m.rcWork.top ? under.top - ph - 2 : std::max((int)m.rcWork.top, (int)m.rcWork.bottom - ph);
    SetWindowPos(window, HWND_TOP, x, y, pw, ph, 0);
    refresh();
    for (int i = 0; i < (int)shown.size(); i++) if (entries[(size_t)shown[(size_t)i]].id == now) at = i;
    refresh();
    if (at >= 0) if (const Widget* s = find("e" + std::to_string(at))) scrollTo(0, s->box.y - panes[0].box.h / 2);
    ShowWindow(window, SW_SHOW);
    if (find("search")) focusOn("search"); else SetFocus(window);
    return true;
}

void Picker::layout() {
    const Look& k = look();
    bool searching = entries.size() > 12;
    double top = searching ? 46 : 0;
    panes.push_back({ { 0, top, width(), height() - top }, k.panel, 0, 0, false, false, false });
    panes.push_back({ { 0, 0, width(), top }, k.panel, 0, 0, false, false, true });
    if (searching) {
        Widget s;
        s.kind = Widget::Field; s.pane = 1; s.id = "search"; s.box = { 8, 7, width() - 16, 32 }; s.text = filter; s.hint = "Search";
        s.change = [this](const string& t) { search(t); };
        add(s);
    }
    shown.clear();
    double y = 5;
    string group;
    vector<string> words = split(lower(filter), ' ');
    for (size_t i = 0; i < entries.size(); i++) {
        const Entry& e = entries[i];
        string all = lower(e.group + " " + e.text);
        if (!std::all_of(words.begin(), words.end(), [&](const string& w) { return has(all, w); })) continue;
        if (e.group != group && !e.group.empty()) { label(0, 14, y + 7, width() - 28, e.group, Type::SmallBold, k.soft, false); y += Line; }
        group = e.group;
        int n = (int)shown.size();
        shown.push_back((int)i);
        Widget r;
        r.kind = Widget::Area; r.id = "e" + std::to_string(n); r.box = { 5, y, width() - 16, Line }; r.stop = false; r.text = e.text;
        bool chosen = e.id == now, marked = n == at;
        r.paint = [this, chosen, marked](Canvas& c, const Widget& w, bool over) {
            const Look& k = look();
            Box b = onScreen(w);
            if (over || marked) c.fill(b, k.accentSoft, 5);
            c.text(b.in(9, 0), w.text, chosen ? Type::Bold : Type::Body, chosen ? k.accent : k.text);
        };
        r.click = [this, n] { choose(n); };
        add(r);
        y += Line;
    }
    if (shown.empty()) label(0, 14, y + 6, width() - 28, "Nothing matches.", Type::Body, k.soft);
    panes[0].content = y + 5;
}

void Picker::choose(int i) {
    if (i < 0 || i >= (int)shown.size() || closing) return;
    closing = true;
    string id = entries[(size_t)shown[(size_t)i]].id;
    HWND owner = parent;
    auto chosen = pick;
    ShowWindow(window, SW_HIDE);
    SetForegroundWindow(owner);
    // The owner lets go of this window later, when nothing of it is running any more.
    PostMessageW(owner, WM_APP + 1, 0, 0);
    if (chosen) chosen(id);
}

bool Picker::key(WPARAM code, bool ctrl, bool shift) {
    if (code == VK_ESCAPE) { if (!closing) { closing = true; ShowWindow(window, SW_HIDE); SetForegroundWindow(parent); PostMessageW(parent, WM_APP + 1, 0, 0); } return true; }
    if (code == VK_DOWN || code == VK_UP) {
        if (shown.empty()) return true;
        at = std::max(0, std::min((int)shown.size() - 1, at + (code == VK_DOWN ? 1 : -1)));
        refresh();
        if (const Widget* w = find("e" + std::to_string(at))) Surface::show(*w);
        return true;
    }
    if (code == VK_RETURN) { choose(at >= 0 ? at : 0); return true; }
    return Surface::key(code, ctrl, shift);
}

LRESULT Picker::handle(UINT m, WPARAM w, LPARAM l) {
    if (m == WM_ACTIVATE && LOWORD(w) == WA_INACTIVE && !closing && IsWindowVisible(window)) { closing = true; ShowWindow(window, SW_HIDE); PostMessageW(parent, WM_APP + 1, 0, 0); return 0; }
    // The list follows every letter.
    if (m == WM_COMMAND && HIWORD(w) == EN_CHANGE && editor() && (HWND)l == editor()) {
        std::wstring t((size_t)GetWindowTextLengthW(editor()) + 1, 0);
        t.resize((size_t)GetWindowTextW(editor(), &t[0], (int)t.size()));
        search(narrow(t.c_str()));
        return 0;
    }
    LRESULT r = Surface::handle(m, w, l);
    if (m == WM_PAINT) { HDC dc = GetDC(window); RECT all; GetClientRect(window, &all); Color c = look().soft; HBRUSH b = CreateSolidBrush(RGB((c >> 16) & 255, (c >> 8) & 255, c & 255)); FrameRect(dc, &all, b); DeleteObject(b); ReleaseDC(window, dc); }
    return r;
}

} // namespace aoc::ui
