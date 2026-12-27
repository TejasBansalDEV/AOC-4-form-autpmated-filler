#include "canvas.h"

#include <algorithm>
#include <cmath>
#include <unordered_map>

using std::max;
using std::min;
#include <objidl.h>
#include <gdiplus.h>

namespace aoc::ui {

namespace gp = Gdiplus;

std::wstring wide(string_view s) {
    if (s.empty()) return L"";
    int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), nullptr, 0);
    std::wstring r((size_t)n, 0);
    MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), &r[0], n);
    return r;
}

string narrow(const wchar_t* s, int length) {
    if (length < 0) length = (int)wcslen(s);
    if (!length) return "";
    int n = WideCharToMultiByte(CP_UTF8, 0, s, length, nullptr, 0, nullptr, nullptr);
    string r((size_t)n, 0);
    WideCharToMultiByte(CP_UTF8, 0, s, length, &r[0], n, nullptr, nullptr);
    return r;
}

static const Look light = { false, 0xF4F6F5, 0xFFFFFF, 0xFFFFFF, 0xD9DFDC, 0x18211D, 0x57635D, 0x0F6B52, 0xFFFFFF, 0xE2F1EB, 0xFFFFFF, 0xEDF1EF, 0xB3261E, 0xFCEBEA, 0x8A5A00, 0xFFF3D9, 0x0F6B52, 0xE2F1EB };
static const Look dark = { true, 0x121614, 0x1B201D, 0x171C19, 0x323A36, 0xE7ECE9, 0x9DA8A2, 0x56C39C, 0x07150F, 0x1D3A30, 0x141917, 0x262D29, 0xFF8A80, 0x3B1D1B, 0xF2BE5C, 0x382B12, 0x56C39C, 0x1D3A30 };
static bool isDark = false;
const Look& look() { return isDark ? dark : light; }
void useDark(bool d) { isDark = d; }

static ULONG_PTR token = 0;
void startDrawing() { gp::GdiplusStartupInput in; gp::GdiplusStartup(&token, &in, nullptr); }

static std::map<std::tuple<int, int, int>, HFONT> fonts;
static HFONT makeFont(const wchar_t* face, int height, int weight, bool italic) { return CreateFontW(height, 0, 0, 0, weight, italic, 0, 0, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH, face); }

HFONT fontFor(Type type, double scale) {
    static const struct { double size; int weight; } kinds[] = { { 14, 400 }, { 14, 600 }, { 12, 400 }, { 12, 600 }, { 17, 600 }, { 25, 600 }, { 14, 400 } };
    int height = -(int)std::lround(kinds[(int)type].size * scale);
    HFONT& f = fonts[{ (int)type, height, 0 }];
    if (!f) f = makeFont(L"Segoe UI", height, kinds[(int)type].weight, false);
    return f;
}

static std::unordered_map<string, Size> measured;

void stopDrawing() {
    for (auto& f : fonts) DeleteObject(f.second);
    fonts.clear();
    measured.clear();
    if (token) gp::GdiplusShutdown(token);
    token = 0;
}

Size measure(const string& text, Type type, double scale, double width) {
    if (text.empty()) return { 0, 0 };
    string key = std::to_string((int)type) + "/" + std::to_string((int)(scale * 100)) + "/" + std::to_string((int)(width * 4)) + "/" + text;
    auto known = measured.find(key);
    if (known != measured.end()) return known->second;
    if (measured.size() > 20000) measured.clear();
    static HDC dc = CreateCompatibleDC(nullptr);
    HGDIOBJ old = SelectObject(dc, fontFor(type, scale));
    RECT r = { 0, 0, width > 0 ? std::max(1L, (LONG)std::floor(width * scale)) : 100000, 0 };
    std::wstring w = wide(text);
    DrawTextW(dc, w.c_str(), (int)w.size(), &r, DT_CALCRECT | DT_NOPREFIX | (width > 0 ? DT_WORDBREAK : 0));
    SelectObject(dc, old);
    return measured[key] = { std::ceil(r.right / scale * 4) / 4 + 0.5, r.bottom / scale };
}

static gp::Color ink(Color c, int alpha = 255) { return gp::Color((BYTE)alpha, (BYTE)(c >> 16), (BYTE)(c >> 8), (BYTE)c); }
static COLORREF ref(Color c) { return RGB((c >> 16) & 255, (c >> 8) & 255, c & 255); }

RECT Canvas::rect(Box b) const { return { (LONG)std::lround(b.x * scale), (LONG)std::lround(b.y * scale), (LONG)std::lround(b.r() * scale), (LONG)std::lround(b.b() * scale) }; }

static void round(gp::GraphicsPath& p, gp::RectF r, float d) {
    d = std::min(d, std::min(r.Width, r.Height));
    p.AddArc(r.X, r.Y, d, d, 180, 90);
    p.AddArc(r.X + r.Width - d, r.Y, d, d, 270, 90);
    p.AddArc(r.X + r.Width - d, r.Y + r.Height - d, d, d, 0, 90);
    p.AddArc(r.X, r.Y + r.Height - d, d, d, 90, 90);
    p.CloseFigure();
}

void Canvas::fill(Box b, Color c, double radius) {
    RECT r = rect(b);
    if (radius <= 0) { HBRUSH h = CreateSolidBrush(ref(c)); FillRect(dc, &r, h); DeleteObject(h); return; }
    gp::Graphics g(dc);
    g.SetSmoothingMode(gp::SmoothingModeAntiAlias);
    g.SetPixelOffsetMode(gp::PixelOffsetModeHalf);
    gp::GraphicsPath p;
    round(p, gp::RectF((float)r.left, (float)r.top, (float)(r.right - r.left), (float)(r.bottom - r.top)), (float)(radius * 2 * scale));
    gp::SolidBrush brush(ink(c));
    g.FillPath(&brush, &p);
}

void Canvas::frame(Box b, Color c, double radius, double width, bool dashed) {
    RECT r = rect(b);
    gp::Graphics g(dc);
    g.SetSmoothingMode(gp::SmoothingModeAntiAlias);
    float w = std::max(1.0f, (float)std::floor(width * scale + 0.25));
    gp::Pen pen(ink(c), w);
    if (dashed) { gp::REAL dash[] = { 4, 3 }; pen.SetDashPattern(dash, 2); }
    gp::RectF f((float)r.left + w / 2 - 0.5f, (float)r.top + w / 2 - 0.5f, (float)(r.right - r.left) - w, (float)(r.bottom - r.top) - w);
    if (radius <= 0) { g.DrawRectangle(&pen, f); return; }
    gp::GraphicsPath p;
    round(p, f, (float)(radius * 2 * scale));
    g.DrawPath(&pen, &p);
}

void Canvas::line(double x, double y, double x2, double y2, Color c, double width) {
    if (x == x2) { fill({ x, y, std::max(width, 1 / scale), y2 - y }, c); return; }
    if (y == y2) { fill({ x, y, x2 - x, std::max(width, 1 / scale) }, c); return; }
    path({ { x, y }, { x2, y2 } }, c, width);
}

void Canvas::path(const vector<std::pair<double, double>>& points, Color c, double width) {
    gp::Graphics g(dc);
    g.SetSmoothingMode(gp::SmoothingModeAntiAlias);
    gp::Pen pen(ink(c), (float)(width * scale));
    pen.SetStartCap(gp::LineCapRound); pen.SetEndCap(gp::LineCapRound); pen.SetLineJoin(gp::LineJoinRound);
    vector<gp::PointF> p;
    for (auto& a : points) p.push_back(gp::PointF((float)(a.first * scale), (float)(a.second * scale)));
    g.DrawLines(&pen, p.data(), (int)p.size());
}

void Canvas::circle(double x, double y, double radius, Color c, bool full) {
    gp::Graphics g(dc);
    g.SetSmoothingMode(gp::SmoothingModeAntiAlias);
    gp::RectF r((float)((x - radius) * scale), (float)((y - radius) * scale), (float)(2 * radius * scale), (float)(2 * radius * scale));
    if (full) { gp::SolidBrush b(ink(c)); g.FillEllipse(&b, r); }
    else { gp::Pen p(ink(c), (float)std::max(1.0, scale)); g.DrawEllipse(&p, r); }
}

void Canvas::text(Box b, const string& s, Type type, Color c, Align align, bool wrap) {
    if (s.empty()) return;
    HGDIOBJ old = SelectObject(dc, fontFor(type, scale));
    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, ref(c));
    RECT r = rect(b);
    std::wstring w = wide(s);
    DrawTextW(dc, w.c_str(), (int)w.size(), &r, DT_NOPREFIX | (align == Align::Right ? DT_RIGHT : align == Align::Center ? DT_CENTER : DT_LEFT) | (wrap ? DT_WORDBREAK : DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS));
    SelectObject(dc, old);
}

void Canvas::page(Box b, const Page& page) {
    fill(b, 0xFFFFFF);
    double z = b.w / page.width;
    auto at = [&](double x, double y) { return std::pair<double, double>(b.x + x * z, b.y + y * z); };
    gp::Graphics g(dc);
    g.SetSmoothingMode(gp::SmoothingModeAntiAlias);
    auto px = [&](double v) { return (float)(v * scale); };
    SetBkMode(dc, TRANSPARENT);
    UINT before = SetTextAlign(dc, TA_BASELINE | TA_LEFT);
    for (int layer = 0; layer < 2; layer++) for (const Op& o : page.ops) {
        if ((o.kind == Op::Text) != (layer == 1)) continue;
        auto p = at(o.x, o.y), q = at(o.x2, o.y2);
        if (o.kind == Op::Fill) { gp::SolidBrush brush(ink(o.color)); g.FillRectangle(&brush, px(p.first), px(p.second), px(q.first - p.first), px(q.second - p.second)); }
        else if (o.kind == Op::Rect) { gp::Pen pen(ink(o.color), std::max(0.7f, px(o.size * z))); g.DrawRectangle(&pen, px(p.first), px(p.second), px(q.first - p.first), px(q.second - p.second)); }
        else if (o.kind == Op::Line) { gp::Pen pen(ink(o.color), std::max(0.7f, px(o.size * z))); g.DrawLine(&pen, px(p.first), px(p.second), px(q.first), px(q.second)); }
        else if (o.kind == Op::Ring || o.kind == Op::Dot) {
            double d = o.size * z;
            gp::RectF r(px(p.first - d), px(p.second - d), px(2 * d), px(2 * d));
            if (o.kind == Op::Dot) { gp::SolidBrush brush(ink(o.color)); g.FillEllipse(&brush, r); } else { gp::Pen pen(ink(o.color), std::max(0.7f, px(0.6 * z))); g.DrawEllipse(&pen, r); }
        }
        else if (o.kind == Op::Text) {
            if (layer == 1) g.Flush(gp::FlushIntentionSync);
            // One font in quarter points for every size, so that words keep the widths they have on paper.
            int height = -(int)std::lround(o.size * z * scale);
            if (height > -3) continue;
            HFONT& f = fonts[{ 100 + o.style, height, 1 }];
            if (!f) f = makeFont(L"Arial", height, o.style == 1 ? 700 : 400, o.style == 2);
            HGDIOBJ old = SelectObject(dc, f);
            SetTextColor(dc, ref(o.color));
            std::wstring w = wide(o.text);
            SIZE now{};
            GetTextExtentPoint32W(dc, w.c_str(), (int)w.size(), &now);
            double should = aoc::textWidth(o.text, o.size, o.style == 1) * z * scale;
            int gap = w.size() > 1 && now.cx > should ? -1 : 0;
            if (gap && now.cx - should > w.size() * 0.6) SetTextCharacterExtra(dc, gap);
            TextOutW(dc, (int)std::lround(p.first * scale), (int)std::lround(p.second * scale), w.c_str(), (int)w.size());
            SetTextCharacterExtra(dc, 0);
            SelectObject(dc, old);
        }
    }
    SetTextAlign(dc, before);
}

void Canvas::clip(Box b) { RECT r = rect(b); SaveDC(dc); IntersectClipRect(dc, r.left, r.top, r.right, r.bottom); }
void Canvas::unclip() { RestoreDC(dc, -1); }

} // namespace aoc::ui
