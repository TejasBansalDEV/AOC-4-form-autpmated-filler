#pragma once
#include "canvas.h"

namespace aoc::ui {

/// Something on the screen. The box is inside its pane, before scrolling.
struct Widget {
    enum Kind { Label, Button, Field, Choice, Select, Check, Area, Paint } kind = Label;
    enum Style { Normal, Primary, Quiet, Danger, Link };
    Box box;
    string id, text;
    Type type = Type::Body;
    Align align = Align::Left;
    Color color = 0, frame = 0;     // 0 is the usual one
    int style = Normal;
    bool wrap = false, enabled = true, on = false, number = false, multi = false;
    string hint;                    // shown in an empty field
    vector<string> options;         // Choice
    std::function<void()> click;
    std::function<void(const string&)> change;
    std::function<void(Canvas&, const Widget&, bool hot)> paint;
    int pane = 0;
    bool stop = true;               // Tab stops here
};

/// A window that draws itself from a list of widgets.
class Surface {
public:
    HWND window = nullptr;
    double scale = 1;
    virtual ~Surface() { if (window) DestroyWindow(window); }

    /// Lays everything out again and paints.
    void refresh();
    void focusOn(const string& id, bool show = true);
    /// Takes over what is typed in the field that has the cursor.
    void commit();
    void say(const string& text, bool bad = false, const string& action = "", std::function<void()> act = nullptr);
    /// Runs something and tells the person when it fails.
    bool guard(const std::function<void()>& f);

    double width() const { return size_.w; }
    double height() const { return size_.h; }
    const vector<Widget>& all() const { return widgets; }
    const Widget* find(const string& id) const;
    Box onScreen(const Widget& w) const;
    const string& focused() const { return focus; }
    HWND editor() const { return edit; }

protected:
    struct Pane { Box box; Color back = 0; double content = 0, scroll = 0; bool edgeRight = false, edgeTop = false, edgeBottom = false; };
    vector<Pane> panes;
    vector<Widget> widgets;
    string hot, focus;
    bool keys = false;              // the keyboard was used last, so the focus is shown

    virtual void layout() = 0;
    virtual LRESULT handle(UINT message, WPARAM w, LPARAM l);
    virtual bool key(WPARAM code, bool ctrl, bool shift);
    virtual void focusMoved() {}
    /// Keys that go to the window even while a field has the cursor
    virtual bool takesKeys(WPARAM) const { return false; }
    virtual void overlay(Canvas&) {}

    bool open(const wchar_t* title, DWORD style, DWORD extended, int x, int y, int w, int h, HWND owner);
    Widget& add(Widget w);
    /// Text that takes the height it needs. Returns that height.
    double label(int pane, double x, double y, double w, const string& text, Type type = Type::Body, Color color = 0, bool wrap = true, Align align = Align::Left);
    /// Returns the width it took.
    double button(int pane, double x, double y, const string& id, const string& text, int style, std::function<void()> click, bool enabled = true, double w = 0);
    void scrollTo(int pane, double y);
    void show(const Widget& w);
    void begin(const string& id, bool select);
    void end();
    void place();
    void step(int by);
    Size size(const string& s, Type t, double w = 0) const { return measure(s, t, scale, w); }
    void activate(const Widget& w);
    void retheme();
    void hush() { toast.text.clear(); toast.act = nullptr; }

private:
    static LRESULT CALLBACK proc(HWND, UINT, WPARAM, LPARAM);
    static LRESULT CALLBACK editProc(HWND, UINT, WPARAM, LPARAM);
    void draw(HDC dc);
    void drawWidget(Canvas& c, const Widget& w);
    int at(double x, double y) const;
    Box toastBox() const;
    struct { double w = 0, h = 0; } size_;
    HWND edit = nullptr;
    WNDPROC oldEdit = nullptr;
    HBRUSH brush = nullptr;
    string pressed, original;
    int bar = -1;                   // pane whose scroll bar is dragged
    double barFrom = 0, barScroll = 0;
    bool tracking = false, leaving = false;
    struct { string text, action; std::function<void()> act; bool bad = false; } toast;
};

} // namespace aoc::ui
