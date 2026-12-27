#pragma once
#include "../core/base.h"
#include "../write/draw.h"

#include <winsock2.h>
#include <windows.h>

namespace aoc::ui {

std::wstring wide(string_view utf8);
string narrow(const wchar_t* s, int length = -1);

/// All places are in units of 1/96 inch, whatever the screen.
struct Box {
    double x = 0, y = 0, w = 0, h = 0;
    double r() const { return x + w; }
    double b() const { return y + h; }
    bool has(double px, double py) const { return px >= x && px < x + w && py >= y && py < y + h; }
    Box in(double dx, double dy) const { return { x + dx, y + dy, w - 2 * dx, h - 2 * dy }; }
    Box down(double d) const { return { x, y + d, w, h }; }
};

using Color = unsigned; // 0xRRGGBB
struct Look { bool dark; Color back, panel, side, line, text, soft, accent, onAccent, accentSoft, field, hover, bad, badSoft, warn, warnSoft, good, goodSoft; };
const Look& look();
void useDark(bool dark);

enum class Type { Body, Bold, Small, SmallBold, Heading, Title, Icon };
enum class Align { Left, Center, Right };

HFONT fontFor(Type type, double scale);
/// Width and height that a text needs. With width 0 it stays on one line.
struct Size { double w, h; };
Size measure(const string& text, Type type, double scale, double width = 0);

/// Draws on a bitmap in memory.
class Canvas {
public:
    HDC dc;
    double scale;
    Canvas(HDC dc, double scale) : dc(dc), scale(scale) {}
    void fill(Box b, Color c, double radius = 0);
    void frame(Box b, Color c, double radius = 0, double width = 1, bool dashed = false);
    void line(double x, double y, double x2, double y2, Color c, double width = 1);
    void circle(double x, double y, double radius, Color c, bool full);
    void path(const vector<std::pair<double, double>>& points, Color c, double width);
    void text(Box b, const string& s, Type type, Color c, Align align = Align::Left, bool wrap = false);
    /// A page of a form, scaled to the width of the box.
    void page(Box b, const Page& page);
    void clip(Box b);
    void unclip();
    RECT rect(Box b) const;
};

void startDrawing();
void stopDrawing();

} // namespace aoc::ui
