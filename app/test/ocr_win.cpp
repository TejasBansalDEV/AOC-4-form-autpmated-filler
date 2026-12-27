// Draws the accounts as a picture and reads them back with the text recognition of Windows.
#include "ocr_test.h"
#include "crash.h"
#include "sample.h"
#include "../read/extract.h"
#include "../read/ocr.h"

#include <windows.h>
#include <objbase.h>

#include <cstdio>

static vector<uint8_t> picture(const vector<vector<string>>& rows, int w, int h, bool rough) {
    BITMAPINFO info{};
    info.bmiHeader = { sizeof(BITMAPINFOHEADER), w, -h, 1, 32, BI_RGB, 0, 0, 0, 0, 0 };
    void* bits = nullptr;
    HDC dc = CreateCompatibleDC(nullptr);
    HBITMAP bitmap = CreateDIBSection(dc, &info, DIB_RGB_COLORS, &bits, nullptr, 0);
    HGDIOBJ old = SelectObject(dc, bitmap);
    RECT all = { 0, 0, w, h };
    FillRect(dc, &all, (HBRUSH)GetStockObject(WHITE_BRUSH));
    SetBkMode(dc, TRANSPARENT);
    if (rough) { SetGraphicsMode(dc, GM_ADVANCED); XFORM turn = { 0.99998f, 0.00698f, -0.00698f, 0.99998f, 0, 0 }; SetWorldTransform(dc, &turn); }
    int y = 120, right[] = { 0, 0, 1130, 1370, 1600 };
    for (auto& row : rows) {
        y += 62;
        for (size_t c = 0; c < row.size(); c++) {
            auto v = c > 2 ? num::parse(row[c]) : optional<Dec>();
            string text = v ? *v == 0 ? "-" : num::show(*v) + (rough ? ".00" : "") : row[c];
            std::u16string t = toUtf16(text);
            HFONT font = CreateFontW(text.size() > 60 ? -19 : -25, 0, 0, 0, 400, 0, 0, 0, DEFAULT_CHARSET, 0, 0, ANTIALIASED_QUALITY, 0, L"Arial");
            HGDIOBJ was = SelectObject(dc, font);
            SetTextAlign(dc, c < 2 ? TA_LEFT : TA_RIGHT);
            TextOutW(dc, c == 0 ? 70 : c == 1 ? 130 : right[c], y, (const wchar_t*)t.c_str(), (int)t.size());
            SelectObject(dc, was);
            DeleteObject(font);
        }
    }
    GdiFlush();
    vector<uint8_t> gray((size_t)w * (size_t)h);
    for (size_t i = 0; i < gray.size(); i++) gray[i] = ((uint8_t*)bits)[i * 4 + 1];
    if (rough) {
        unsigned seed = 7;
        auto next = [&] { seed = seed * 1103515245u + 12345u; return seed >> 8; };
        for (uint8_t& g : gray) if (g > 242) g = 242;
        for (int i = 0; i < 25000; i++) gray[next() % gray.size()] = (uint8_t)(120 + next() % 105);
    }
    SelectObject(dc, old);
    DeleteObject(bitmap);
    DeleteDC(dc);
    return gray;
}

static string scanPdf(const vector<uint8_t>& gray, int w, int h) {
    string data = deflate(string_view((const char*)gray.data(), gray.size()), false), pdf = "%PDF-1.4\n", content = "q 595 0 0 842 0 0 cm /I Do Q";
    vector<size_t> at;
    auto object = [&](const string& body) { at.push_back(pdf.size()); pdf += std::to_string(at.size()) + " 0 obj\n" + body + "\nendobj\n"; };
    object("<</Type/Catalog/Pages 2 0 R>>");
    object("<</Type/Pages/Kids[3 0 R]/Count 1>>");
    object("<</Type/Page/Parent 2 0 R/MediaBox[0 0 595 842]/Contents 4 0 R/Resources<</XObject<</I 5 0 R>>>>>>");
    object("<</Length " + std::to_string(content.size()) + ">>stream\n" + content + "\nendstream");
    object("<</Type/XObject/Subtype/Image/Width " + std::to_string(w) + "/Height " + std::to_string(h) + "/ColorSpace/DeviceGray/BitsPerComponent 8/Filter/FlateDecode/Length " + std::to_string(data.size()) + ">>stream\n" + data + "\nendstream");
    size_t table = pdf.size();
    pdf += "xref\n0 6\n0000000000 65535 f \n";
    for (size_t a : at) { char s[30]; snprintf(s, sizeof s, "%010u 00000 n \n", (unsigned)a); pdf += s; }
    return pdf + "trailer<</Size 6/Root 1 0 R>>\nstartxref\n" + std::to_string(table) + "\n%%EOF\n";
}

static string bmp(const vector<uint8_t>& gray, int w, int h) {
    int line = (w * 3 + 3) / 4 * 4;
    BITMAPFILEHEADER f = { 0x4D42, (DWORD)(54 + line * h), 0, 0, 54 };
    BITMAPINFOHEADER i = { sizeof i, w, h, 1, 24, BI_RGB, 0, 0, 0, 0, 0 };
    string s((const char*)&f, sizeof f);
    s.append((const char*)&i, sizeof i);
    for (int y = h - 1; y >= 0; y--) { string r; for (int x = 0; x < w; x++) r.append(3, (char)gray[(size_t)y * (size_t)w + (size_t)x]); r.resize((size_t)line); s += r; }
    return s;
}

void ocrTest(const string& work, const vector<vector<string>>& accounts, const std::function<void(bool, const string&)>& check) {
    tellCrashes();
    CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    ScanPage scan = windowsScanner();
    if (!scan) { puts("  skipped: this Windows has no text recognition"); return; }
    Filing right = sample();
    static const char* keys[] = { "bs.share_capital", "bs.reserves", "bs.lt_borrow", "bs.tp_msme", "bs.tp_other", "bs.other_cl", "bs.st_prov", "bs.ppe", "bs.inventory", "bs.receivables", "bs.cash" };
    for (int kind = 0; kind < 3; kind++) {
        bool rough = kind == 1;
        string what = kind == 0 ? "scan" : rough ? "rough scan" : "photo", path = joinPath(work, kind == 2 ? "photo.bmp" : rough ? "rough.pdf" : "scan.pdf");
        int w = 1654, h = 2339;
        auto gray = picture(accounts, w, h, rough);
        writeFile(path, kind == 2 ? bmp(gray, w, h) : scanPdf(gray, w, h));
        // The recognised words go to a file beside the scan, to see why a figure was misread.
        string words;
        FoundSet set = readAccounts(path, [&](const string& file, int page) {
            vector<Seen> seen = scan(file, page);
            for (const Seen& w : seen) { char at[80]; snprintf(at, sizeof at, "%.1f %.1f %.1f %.1f ", w.left, w.right, w.mid, w.height); words += at + w.text + "\n"; }
            return seen;
        });
        writeFile(joinPath(work, "words-" + std::to_string(kind) + ".log"), words);
        Filing f;
        if (!set.rows.empty()) apply(set, f);
        int read = 0;
        for (const char* k : keys) for (const char* y : { ".cy", ".py" }) {
            string got = f.get(string(k) + y), want = right.get(string(k) + y);
            if (got.empty()) { if (!rough) check(false, what + " reads " + k + y); continue; }
            read++;
            check(got == want, what + " " + k + y + ": " + got + " should be " + want);
            check(f.unconfirmed.count(string(k) + y) > 0, what + " asks to compare " + k + y);
        }
        check(read >= 18, what + " reads most figures, got " + std::to_string(read) + " of 22");
        printf("  %s: %d of 22 figures\n", what.c_str(), read);
    }
}
