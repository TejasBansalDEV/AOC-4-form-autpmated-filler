#include "surface.h"

#include <algorithm>
#include <cmath>
#include <windowsx.h>

namespace aoc::ui {

static const double Row = 34;

static double scaleOf(HWND w) {
    using Fn = UINT(WINAPI*)(HWND);
    static Fn dpi = (Fn)(void*)GetProcAddress(GetModuleHandleW(L"user32.dll"), "GetDpiForWindow");
    if (dpi) if (UINT d = dpi(w)) return d / 96.0;
    HDC dc = GetDC(nullptr);
    double s = GetDeviceCaps(dc, LOGPIXELSX) / 96.0;
    ReleaseDC(nullptr, dc);
    return s;
}

bool Surface::open(const wchar_t* title, DWORD style, DWORD extended, int x, int y, int w, int h, HWND owner) {
    HINSTANCE self = GetModuleHandleW(nullptr);
    static bool once = false;
    if (!once) {
        WNDCLASSEXW c{};
        c.cbSize = sizeof c;
        c.style = CS_DBLCLKS;
        c.lpfnWndProc = proc;
        c.hInstance = self;
        c.hIcon = LoadIconW(self, MAKEINTRESOURCEW(1));
        c.hCursor = LoadCursorW(nullptr, IDC_ARROW);
        c.lpszClassName = L"Aoc4Surface";
        RegisterClassExW(&c);
        once = true;
    }
    HWND made = CreateWindowExW(extended, L"Aoc4Surface", title, style, x, y, w, h, owner, nullptr, self, this);
    if (made) retheme();
    return made != nullptr;
}

void Surface::retheme() {
    using Fn = HRESULT(WINAPI*)(HWND, DWORD, const void*, DWORD);
    static HMODULE dwm = LoadLibraryW(L"dwmapi.dll");
    static Fn set = dwm ? (Fn)(void*)GetProcAddress(dwm, "DwmSetWindowAttribute") : nullptr;
    BOOL on = look().dark;
    if (set) if (set(window, 20, &on, sizeof on) != 0) set(window, 19, &on, sizeof on);
    if (brush) DeleteObject(brush);
    brush = nullptr;
}

LRESULT CALLBACK Surface::proc(HWND h, UINT m, WPARAM w, LPARAM l) {
    if (m == WM_NCCREATE) {
        auto* s = (Surface*)((CREATESTRUCTW*)l)->lpCreateParams;
        s->window = h;
        s->scale = scaleOf(h);
        SetWindowLongPtrW(h, GWLP_USERDATA, (LONG_PTR)s);
    }
    auto* s = (Surface*)GetWindowLongPtrW(h, GWLP_USERDATA);
    if (!s) return DefWindowProcW(h, m, w, l);
    if (m == WM_NCDESTROY) { SetWindowLongPtrW(h, GWLP_USERDATA, 0); s->window = nullptr; s->edit = nullptr; return DefWindowProcW(h, m, w, l); }
    LRESULT r = 0;
    // No exception may go through Windows.
    try { return s->handle(m, w, l); }
    catch (const std::exception& e) { s->say(e.what(), true); }
    return r;
}

bool Surface::guard(const std::function<void()>& f) {
    try { f(); return true; }
    catch (const std::bad_alloc&) { say("There is not enough memory for this.", true); }
    catch (const std::exception& e) { say(e.what(), true); }
    return false;
}

Widget& Surface::add(Widget w) { widgets.push_back(std::move(w)); return widgets.back(); }

double Surface::label(int pane, double x, double y, double w, const string& text, Type type, Color color, bool wrap, Align align) {
    Size s = size(text, type, wrap ? w : 0);
    Widget l;
    l.pane = pane; l.box = { x, y, w, s.h }; l.text = text; l.type = type; l.color = color; l.wrap = wrap; l.align = align;
    add(l);
    return s.h;
}

double Surface::button(int pane, double x, double y, const string& id, const string& text, int style, std::function<void()> click, bool enabled, double w) {
    Widget b;
    b.kind = Widget::Button;
    if (w <= 0) w = size(text, style == Widget::Primary ? Type::Bold : Type::Body).w + (style == Widget::Link ? 0 : 28);
    b.pane = pane; b.box = { x, y, w, style == Widget::Link ? 24 : Row }; b.id = id; b.text = text; b.style = style; b.click = std::move(click); b.enabled = enabled; b.align = Align::Center;
    add(b);
    return w;
}

const Widget* Surface::find(const string& id) const { for (const Widget& w : widgets) if (!id.empty() && w.id == id) return &w; return nullptr; }

Box Surface::onScreen(const Widget& w) const { Box b = w.box; if (w.pane < (int)panes.size()) { b.x += panes[(size_t)w.pane].box.x; b.y += panes[(size_t)w.pane].box.y - panes[(size_t)w.pane].scroll; } return b; }

int Surface::at(double x, double y) const {
    for (size_t i = widgets.size(); i-- > 0;) {
        const Widget& w = widgets[i];
        if (!w.enabled || w.id.empty() || w.pane >= (int)panes.size() || !panes[(size_t)w.pane].box.has(x, y)) continue;
        if (onScreen(w).has(x, y)) return (int)i;
    }
    return -1;
}

void Surface::refresh() {
    if (!window) return;
    RECT r;
    GetClientRect(window, &r);
    size_.w = r.right / scale;
    size_.h = r.bottom / scale;
    vector<double> scrolls;
    for (const Pane& p : panes) scrolls.push_back(p.scroll);
    widgets.clear();
    panes.clear();
    layout();
    for (size_t i = 0; i < panes.size(); i++) {
        double most = 0;
        for (const Widget& w : widgets) if (w.pane == (int)i) most = std::max(most, w.box.b());
        panes[i].content = std::max(panes[i].content, most);
        if (i < scrolls.size()) panes[i].scroll = std::max(0.0, std::min(scrolls[i], panes[i].content - panes[i].box.h));
    }
    if (edit && !find(focus)) end();
    if (edit) place();
    InvalidateRect(window, nullptr, FALSE);
}

void Surface::scrollTo(int pane, double y) {
    if (pane < 0 || pane >= (int)panes.size()) return;
    Pane& p = panes[(size_t)pane];
    y = std::max(0.0, std::min(y, p.content - p.box.h));
    if (y == p.scroll) return;
    p.scroll = y;
    if (edit) {
        const Widget* w = find(focus);
        if (w && w->pane == pane) {
            Box b = onScreen(*w);
            if (b.y < p.box.y || b.b() > p.box.b()) { commit(); end(); } else place();
        }
    }
    InvalidateRect(window, nullptr, FALSE);
}

void Surface::show(const Widget& w) {
    Pane& p = panes[(size_t)w.pane];
    if (w.box.y - 60 < p.scroll) scrollTo(w.pane, w.box.y - 60);
    else if (w.box.b() + 40 > p.scroll + p.box.h) scrollTo(w.pane, w.box.b() + 40 - p.box.h);
}

// ---- Typing

void Surface::place() {
    const Widget* w = find(focus);
    if (!w || !edit) return;
    Box b = onScreen(*w);
    double line = size("Ag", Type::Body).h;
    Box in = w->multi ? Box{ b.x + 9, b.y + 7, b.w - 16, b.h - 12 } : Box{ b.x + 9, b.y + (b.h - line) / 2, b.w - 18, line };
    RECT r = { (LONG)std::lround(in.x * scale), (LONG)std::lround(in.y * scale), (LONG)std::lround(in.r() * scale), (LONG)std::lround(in.b() * scale) };
    SetWindowPos(edit, nullptr, r.left, r.top, r.right - r.left, r.bottom - r.top + 1, SWP_NOZORDER | SWP_NOACTIVATE);
}

void Surface::begin(const string& id, bool select) {
    const Widget* w = find(id);
    if (!w) return;
    if (edit) end();
    focus = id;
    original = w->text;
    if (!toast.bad) hush();
    DWORD style = WS_CHILD | WS_VISIBLE | (w->multi ? ES_MULTILINE | ES_AUTOVSCROLL : ES_AUTOHSCROLL) | (w->align == Align::Right ? ES_RIGHT : ES_LEFT);
    edit = CreateWindowExW(0, L"EDIT", wide(replaceAll(w->text, "\n", "\r\n")).c_str(), style, 0, 0, 10, 10, window, nullptr, GetModuleHandleW(nullptr), nullptr);
    SendMessageW(edit, EM_SETMARGINS, EC_LEFTMARGIN | EC_RIGHTMARGIN, 0);
    SendMessageW(edit, WM_SETFONT, (WPARAM)fontFor(Type::Body, scale), TRUE);
    SendMessageW(edit, EM_LIMITTEXT, 4000, 0);
    if (!w->hint.empty()) SendMessageW(edit, 0x1501 /* EM_SETCUEBANNER */, TRUE, (LPARAM)wide(w->hint).c_str());
    SetWindowLongPtrW(edit, GWLP_USERDATA, (LONG_PTR)this);
    oldEdit = (WNDPROC)SetWindowLongPtrW(edit, GWLP_WNDPROC, (LONG_PTR)editProc);
    place();
    SetFocus(edit);
    if (select) SendMessageW(edit, EM_SETSEL, 0, -1);
    focusMoved();
    InvalidateRect(window, nullptr, FALSE);
}

void Surface::end() {
    if (!edit) return;
    HWND e = edit;
    edit = nullptr;
    leaving = true;
    DestroyWindow(e);
    leaving = false;
}

void Surface::commit() {
    if (!edit || leaving) return;
    const Widget* w = find(focus);
    if (!w) return;
    std::wstring text((size_t)GetWindowTextLengthW(edit) + 1, 0);
    text.resize((size_t)GetWindowTextW(edit, &text[0], (int)text.size()));
    string now = trim(replaceAll(narrow(text.c_str(), (int)text.size()), "\r\n", "\n"));
    if (now == original) return;
    original = now;
    if (auto change = w->change) guard([&] { change(now); });
}

LRESULT CALLBACK Surface::editProc(HWND h, UINT m, WPARAM w, LPARAM l) {
    auto* s = (Surface*)GetWindowLongPtrW(h, GWLP_USERDATA);
    WNDPROC old = s->oldEdit;
    if (m == WM_KEYDOWN) {
        bool shift = GetKeyState(VK_SHIFT) < 0, ctrl = GetKeyState(VK_CONTROL) < 0;
        const Widget* f = s->find(s->focus);
        bool multi = f && f->multi;
        if (s->takesKeys(w) && s->key(w, ctrl, shift)) return 0;
        if (w == VK_TAB || (w == VK_RETURN && !(multi && shift))) { s->keys = true; s->commit(); s->step(shift && w == VK_TAB ? -1 : 1); return 0; }
        if (w == VK_ESCAPE) { SetWindowTextW(h, wide(s->original).c_str()); s->key(w, ctrl, shift); return 0; }
        if ((w == VK_UP || w == VK_DOWN) && !multi && f) {
            // The nearest field above or below in the same column
            const Widget* best = nullptr;
            for (const Widget& o : s->widgets) {
                if (o.kind != Widget::Field || !o.enabled || o.pane != f->pane || std::fabs(o.box.x - f->box.x) > 2) continue;
                if (w == VK_UP ? o.box.y < f->box.y && (!best || o.box.y > best->box.y) : o.box.y > f->box.y && (!best || o.box.y < best->box.y)) best = &o;
            }
            if (best) { string id = best->id; s->commit(); s->focusOn(id); return 0; }
        }
        if (ctrl && w == 'A') { SendMessageW(h, EM_SETSEL, 0, -1); return 0; }
        if (ctrl || w == VK_PRIOR || w == VK_NEXT || (w >= VK_F1 && w <= VK_F12)) if (s->key(w, ctrl, shift)) return 0;
    }
    if (m == WM_CHAR && (w == VK_TAB || w == VK_ESCAPE || w == 1 || (w == VK_RETURN && GetKeyState(VK_SHIFT) >= 0))) return 0;
    if (m == WM_MOUSEWHEEL) return SendMessageW(s->window, m, w, l);
    if (m == WM_KILLFOCUS && !s->leaving) { LRESULT r = CallWindowProcW(old, h, m, w, l); s->commit(); return r; }
    return CallWindowProcW(old, h, m, w, l);
}

// ---- Moving with the keyboard

void Surface::focusOn(const string& id, bool visible) {
    const Widget* w = find(id);
    if (!w || !w->enabled) return;
    if (visible) show(*w);
    if (w->kind == Widget::Field) { begin(id, true); return; }
    end();
    focus = id;
    SetFocus(window);
    focusMoved();
    InvalidateRect(window, nullptr, FALSE);
}

void Surface::step(int by) {
    vector<size_t> stops;
    size_t now = 0;
    bool known = false;
    for (size_t i = 0; i < widgets.size(); i++) {
        if (widgets[i].id.empty() || !widgets[i].enabled || !widgets[i].stop) continue;
        if (widgets[i].id == focus) { now = stops.size(); known = true; }
        stops.push_back(i);
    }
    if (stops.empty()) return;
    size_t n = stops.size(), next = known ? (now + n + (size_t)(by + (int)n)) % n : by > 0 ? 0 : n - 1;
    focusOn(string(widgets[stops[next]].id));
}

void Surface::activate(const Widget& w) {
    auto click = w.click;
    auto change = w.change;
    if (w.kind == Widget::Choice && change) {
        size_t i = 0;
        while (i < w.options.size() && w.options[i] != w.text) i++;
        string next = i + 1 < w.options.size() ? w.options[i + 1] : i >= w.options.size() ? w.options[0] : "";
        guard([&] { change(next); });
    }
    else if (click) guard(click);
}

bool Surface::key(WPARAM code, bool, bool shift) {
    if (code == VK_TAB) { keys = true; step(shift ? -1 : 1); return true; }
    if (code == VK_PRIOR || code == VK_NEXT) { if (!panes.empty()) scrollTo(0, panes[0].scroll + (code == VK_NEXT ? 0.9 : -0.9) * panes[0].box.h); return true; }
    const Widget* w = find(focus);
    if (w && (code == VK_RETURN || code == VK_SPACE)) { Widget copy = *w; activate(copy); return true; }
    if (w && w->kind == Widget::Choice && (code == VK_LEFT || code == VK_RIGHT)) {
        auto change = w->change;
        size_t i = 0, n = w->options.size();
        while (i < n && w->options[i] != w->text) i++;
        string next = w->options[i >= n ? 0 : (i + (code == VK_RIGHT ? 1 : n - 1)) % n];
        guard([&] { change(next); });
        return true;
    }
    if (code == VK_UP || code == VK_DOWN) { if (!panes.empty()) scrollTo(0, panes[0].scroll + (code == VK_DOWN ? 60 : -60)); return true; }
    if (code == VK_HOME || code == VK_END) { if (!panes.empty()) scrollTo(0, code == VK_HOME ? 0 : panes[0].content); return true; }
    return false;
}

// ---- Messages

void Surface::say(const string& text, bool bad, const string& action, std::function<void()> act) {
    toast.text = text;
    toast.bad = bad;
    toast.action = action;
    toast.act = std::move(act);
    if (!window) return;
    SetTimer(window, 1, bad || !action.empty() ? 12000 : 5000, nullptr);
    InvalidateRect(window, nullptr, FALSE);
}

Box Surface::toastBox() const {
    double w = std::min(620.0, size_.w - 40), inner = w - 40 - (toast.action.empty() ? 0 : size(toast.action, Type::Bold).w + 24);
    Size s = size(toast.text, Type::Body, inner);
    w -= inner - std::min(inner, s.w + 4);
    double h = std::max(44.0, s.h + 24);
    return { (size_.w - w) / 2, size_.h - h - 24, w, h };
}

LRESULT Surface::handle(UINT m, WPARAM w, LPARAM l) {
    switch (m) {
    case WM_ERASEBKGND: return 1;
    case WM_PAINT: {
        PAINTSTRUCT p;
        HDC dc = BeginPaint(window, &p);
        RECT r;
        GetClientRect(window, &r);
        HDC mem = CreateCompatibleDC(dc);
        HBITMAP bitmap = CreateCompatibleBitmap(dc, std::max(1L, r.right), std::max(1L, r.bottom));
        HGDIOBJ old = SelectObject(mem, bitmap);
        draw(mem);
        BitBlt(dc, 0, 0, r.right, r.bottom, mem, 0, 0, SRCCOPY);
        SelectObject(mem, old);
        DeleteObject(bitmap);
        DeleteDC(mem);
        EndPaint(window, &p);
        return 0;
    }
    case WM_PRINTCLIENT: draw((HDC)w); return 0;
    case WM_SIZE: if (w != SIZE_MINIMIZED) refresh(); return 0;
    case 0x02E0 /* WM_DPICHANGED */: {
        commit();
        end();
        scale = LOWORD(w) / 96.0;
        RECT* r = (RECT*)l;
        SetWindowPos(window, nullptr, r->left, r->top, r->right - r->left, r->bottom - r->top, SWP_NOZORDER | SWP_NOACTIVATE);
        refresh();
        return 0;
    }
    case WM_CTLCOLOREDIT: {
        const Look& k = look();
        auto ref = [](Color c) { return RGB((c >> 16) & 255, (c >> 8) & 255, c & 255); };
        SetTextColor((HDC)w, ref(k.text));
        SetBkColor((HDC)w, ref(k.field));
        if (!brush) brush = CreateSolidBrush(ref(k.field));
        return (LRESULT)brush;
    }
    case WM_SETFOCUS: if (edit) SetFocus(edit); return 0;
    case WM_MOUSEMOVE: {
        double x = GET_X_LPARAM(l) / scale, y = GET_Y_LPARAM(l) / scale;
        if (bar >= 0) { Pane& p = panes[(size_t)bar]; scrollTo(bar, barScroll + (y - barFrom) * p.content / p.box.h); return 0; }
        if (!tracking) { TRACKMOUSEEVENT t = { sizeof t, TME_LEAVE, window, 0 }; TrackMouseEvent(&t); tracking = true; }
        int i = at(x, y);
        string now = i < 0 ? "" : widgets[(size_t)i].id;
        if (now != hot) { hot = now; InvalidateRect(window, nullptr, FALSE); }
        return 0;
    }
    case WM_MOUSELEAVE: tracking = false; if (!hot.empty()) { hot.clear(); InvalidateRect(window, nullptr, FALSE); } return 0;
    case WM_SETCURSOR:
        if ((HWND)w == window && LOWORD(l) == HTCLIENT) {
            const Widget* h = find(hot);
            SetCursor(LoadCursorW(nullptr, !h ? IDC_ARROW : h->kind == Widget::Field ? IDC_IBEAM : IDC_HAND));
            return TRUE;
        }
        break;
    case WM_LBUTTONDOWN: case WM_LBUTTONDBLCLK: {
        double x = GET_X_LPARAM(l) / scale, y = GET_Y_LPARAM(l) / scale;
        keys = false;
        if (!toast.text.empty() && toastBox().has(x, y)) {
            auto act = toast.act;
            bool hit = act && x > toastBox().r() - size(toast.action, Type::Bold).w - 32;
            toast.text.clear();
            InvalidateRect(window, nullptr, FALSE);
            if (hit) { commit(); guard(act); }
            return 0;
        }
        for (size_t i = 0; i < panes.size(); i++) if (panes[i].content > panes[i].box.h + 1 && panes[i].box.has(x, y) && x > panes[i].box.r() - 14) {
            bar = (int)i;
            barFrom = y;
            double size = panes[i].box.h * panes[i].box.h / panes[i].content, top = panes[i].box.y + panes[i].scroll * panes[i].box.h / panes[i].content;
            if (y < top || y > top + size) scrollTo(bar, (y - panes[i].box.y - size / 2) * panes[i].content / panes[i].box.h);
            barScroll = panes[i].scroll;
            SetCapture(window);
            return 0;
        }
        commit();                                  // this can lay everything out again
        int i = at(x, y);
        if (i < 0) { end(); focus.clear(); SetFocus(window); focusMoved(); InvalidateRect(window, nullptr, FALSE); return 0; }
        const Widget& hit = widgets[(size_t)i];
        if (hit.kind == Widget::Field) {
            string id = hit.id;
            begin(id, false);
            RECT r;
            GetWindowRect(edit, &r);
            POINT p = { GET_X_LPARAM(l), GET_Y_LPARAM(l) };
            ClientToScreen(window, &p);
            LPARAM inside = MAKELPARAM(std::max(0L, std::min(p.x - r.left, r.right - r.left - 1)), std::max(0L, std::min(p.y - r.top, r.bottom - r.top - 1)));
            if (m == WM_LBUTTONDBLCLK) SendMessageW(edit, EM_SETSEL, 0, -1);
            else { SendMessageW(edit, WM_LBUTTONDOWN, w, inside); if (GetKeyState(VK_LBUTTON) >= 0) SendMessageW(edit, WM_LBUTTONUP, 0, inside); }
            return 0;
        }
        end();
        pressed = hit.id;
        SetCapture(window);
        SetFocus(window);
        InvalidateRect(window, nullptr, FALSE);
        return 0;
    }
    case WM_LBUTTONUP: {
        if (bar >= 0) { bar = -1; ReleaseCapture(); return 0; }
        if (pressed.empty()) return 0;
        string was = pressed;
        pressed.clear();
        ReleaseCapture();
        InvalidateRect(window, nullptr, FALSE);
        double x = GET_X_LPARAM(l) / scale, y = GET_Y_LPARAM(l) / scale;
        int i = at(x, y);
        if (i < 0 || widgets[(size_t)i].id != was) return 0;
        Widget hit = widgets[(size_t)i];
        if (hit.stop) { focus = hit.id; focusMoved(); }
        if (hit.kind == Widget::Choice && hit.change && !hit.options.empty()) {
            size_t n = hit.options.size(), k = std::min(n - 1, (size_t)((x - onScreen(hit).x) / hit.box.w * (double)n));
            string next = hit.options[k] == hit.text ? "" : hit.options[k];
            guard([&] { hit.change(next); });
        }
        else if (hit.click) guard(hit.click);
        return 0;
    }
    case WM_CAPTURECHANGED: bar = -1; pressed.clear(); return 0;
    case WM_MOUSEWHEEL: {
        POINT p = { GET_X_LPARAM(l), GET_Y_LPARAM(l) };
        ScreenToClient(window, &p);
        for (size_t i = 0; i < panes.size(); i++) if (panes[i].box.has(p.x / scale, p.y / scale)) { scrollTo((int)i, panes[i].scroll - GET_WHEEL_DELTA_WPARAM(w) / 120.0 * 100); break; }
        return 0;
    }
    case WM_KEYDOWN: if (key(w, GetKeyState(VK_CONTROL) < 0, GetKeyState(VK_SHIFT) < 0)) return 0; break;
    case WM_TIMER: if (w == 1) { KillTimer(window, 1); toast.text.clear(); InvalidateRect(window, nullptr, FALSE); return 0; } break;
    }
    return DefWindowProcW(window, m, w, l);
}

// ---- Painting

void Surface::drawWidget(Canvas& c, const Widget& w) {
    const Look& k = look();
    Box b = onScreen(w);
    bool over = w.enabled && !w.id.empty() && hot == w.id, down = pressed == w.id && over, here = !w.id.empty() && focus == w.id;
    Color ink = w.color ? w.color : k.text;
    if (!w.enabled) ink = k.soft;
    switch (w.kind) {
    case Widget::Label: c.text(b, w.text, w.type, ink, w.align, w.wrap); break;
    case Widget::Button: {
        if (w.style == Widget::Primary) { c.fill(b, w.enabled ? k.accent : k.line, 6); if (over) c.frame(b.in(2, 2), k.onAccent, 4); c.text(b, w.text, Type::Bold, w.enabled ? k.onAccent : k.soft, Align::Center); }
        else if (w.style == Widget::Link) { c.text(b, w.text, w.type, w.enabled ? w.color ? w.color : k.accent : k.soft, w.align); if (over) { double wide = std::min(b.w, size(w.text, w.type).w); c.line(b.x + (w.align == Align::Center ? (b.w - wide) / 2 : 0), b.y + b.h - 4, b.x + (w.align == Align::Center ? (b.w - wide) / 2 : 0) + wide, b.y + b.h - 4, k.accent); } }
        else {
            if (w.style != Widget::Quiet || over || w.on) c.fill(b, w.on ? k.accentSoft : over ? k.hover : k.panel, 6);
            if (w.style != Widget::Quiet) c.frame(b, k.line, 6);
            Box in = w.align == Align::Left ? b.in(12, 0) : b;
            c.text(in, w.text, w.on ? Type::Bold : w.type, w.style == Widget::Danger ? k.bad : w.on ? k.accent : ink, w.align);
        }
        if (down) c.frame(b, k.accent, 6);
        break;
    }
    case Widget::Field: {
        bool typing = here && edit;
        c.fill(b, w.enabled ? k.field : k.back, 5);
        c.frame(b, typing ? k.accent : w.frame ? w.frame : over ? k.soft : k.line, 5, typing ? 2 : 1);
        if (typing) break;
        string shown = w.text;
        if (w.number) if (auto n = num::parse(w.text)) shown = num::show(*n);
        Box in = b.in(9, w.multi ? 7 : 0);
        if (shown.empty()) c.text(in, w.hint, Type::Body, k.soft, w.align, w.multi); else c.text(in, shown, Type::Body, ink, w.align, w.multi);
        break;
    }
    case Widget::Choice: {
        c.fill(b, k.field, 5);
        double each = b.w / (double)std::max((size_t)1, w.options.size());
        for (size_t i = 0; i < w.options.size(); i++) {
            Box s = { b.x + each * (double)i, b.y, each, b.h };
            bool on = w.options[i] == w.text;
            if (on) c.fill(s.in(3, 3), k.accentSoft, 4);
            else if (i) c.line(s.x, s.y + 8, s.x, s.b() - 8, k.line);
            c.text(s, w.options[i], on ? Type::Bold : Type::Body, on ? k.accent : k.soft, Align::Center);
        }
        c.frame(b, w.frame ? w.frame : over ? k.soft : k.line, 5);
        break;
    }
    case Widget::Select:
        c.fill(b, k.field, 5);
        c.frame(b, w.frame ? w.frame : over ? k.soft : k.line, 5);
        c.text({ b.x + 9, b.y, b.w - 32, b.h }, w.text.empty() ? w.hint : w.text, Type::Body, w.text.empty() ? k.soft : ink);
        c.path({ { b.r() - 18, b.y + b.h / 2 - 2 }, { b.r() - 14, b.y + b.h / 2 + 2 }, { b.r() - 10, b.y + b.h / 2 - 2 } }, k.soft, 1.5);
        break;
    case Widget::Check: {
        double y = b.y + (b.h - 16) / 2;
        Box s = { b.x, y, 16, 16 };
        c.fill(s, w.on ? k.accent : k.field, 4);
        if (!w.on) c.frame(s, over ? k.accent : k.soft, 4);
        else c.path({ { s.x + 4, s.y + 8.5 }, { s.x + 7, s.y + 11.5 }, { s.x + 12, s.y + 5 } }, k.onAccent, 1.8);
        c.text({ b.x + 24, b.y, b.w - 24, b.h }, w.text, w.type, ink, Align::Left, w.wrap);
        break;
    }
    case Widget::Area: case Widget::Paint: break;
    }
    if (w.paint) w.paint(c, w, over);
    if (here && keys && w.kind != Widget::Field) c.frame(b.in(-2, -2), k.accent, 7, 2);
}

void Surface::draw(HDC dc) {
    const Look& k = look();
    Canvas c(dc, scale);
    c.fill({ 0, 0, size_.w + 1, size_.h + 1 }, k.back);
    for (size_t i = 0; i < panes.size(); i++) {
        const Pane& p = panes[i];
        if (p.back) c.fill(p.box, p.back);
        c.clip(p.box);
        for (const Widget& w : widgets) {
            if (w.pane != (int)i) continue;
            Box b = onScreen(w);
            if (b.b() < p.box.y - 4 || b.y > p.box.b() + 4) continue;
            drawWidget(c, w);
        }
        if (p.content > p.box.h + 1) {
            double size = std::max(28.0, p.box.h * p.box.h / p.content), room = p.box.h - size, top = p.box.y + room * p.scroll / std::max(1.0, p.content - p.box.h);
            c.fill({ p.box.r() - 9, top + 2, 5, size - 4 }, bar == (int)i ? k.soft : k.line, 2.5);
        }
        c.unclip();
        if (p.edgeRight) c.line(p.box.r() - 1, p.box.y, p.box.r() - 1, p.box.b(), k.line);
        if (p.edgeTop) c.line(p.box.x, p.box.y, p.box.r(), p.box.y, k.line);
        if (p.edgeBottom) c.line(p.box.x, p.box.b() - 1, p.box.r(), p.box.b() - 1, k.line);
    }
    overlay(c);
    if (!toast.text.empty()) {
        Box b = toastBox();
        Color back = toast.bad ? k.bad : k.dark ? 0xE7ECE9 : 0x18211D, ink = toast.bad ? k.dark ? 0x2A0B08 : 0xFFFFFF : k.dark ? 0x18211D : 0xFFFFFF;
        c.fill(b, back, 8);
        double action = toast.action.empty() ? 0 : size(toast.action, Type::Bold).w + 24;
        Size s = size(toast.text, Type::Body, b.w - 40 - action);
        c.text({ b.x + 20, b.y + (b.h - s.h) / 2, b.w - 38 - action, s.h + 2 }, toast.text, Type::Body, ink, Align::Left, true);
        if (action > 0) c.text({ b.r() - action, b.y, action - 16, b.h }, toast.action, Type::Bold, toast.bad ? ink : k.dark ? 0x0F6B52 : 0x7BE0BC, Align::Right);
    }
}

} // namespace aoc::ui
