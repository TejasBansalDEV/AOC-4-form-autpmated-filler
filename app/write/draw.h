#pragma once
#include "../core/filing.h"

namespace aoc {

/// One thing drawn on a page. Both the PDF and the preview on screen are made from the same list.
struct Op {
    enum Kind { Text, Line, Rect, Fill, Ring, Dot } kind;
    double x = 0, y = 0, x2 = 0, y2 = 0; // from the top left, in points. For text, y is the base line.
    double size = 0;                     // of the letters, of a line or of a circle
    int style = 0;                       // 0 regular, 1 bold, 2 italic
    unsigned color = 0;
    string text;
};
struct Page { double width = 612, height = 792; vector<Op> ops; };

double textWidth(const string& utf8, double size, bool bold);
vector<string> wrapText(const string& text, double width, double size, bool bold);

/// The filing in the layout of the form on the MCA website.
vector<Page> drawForm(const Filing& f);
/// What to write on each of the eight pages of the form of 2015.
vector<Page> drawOldForm(const Filing& f);

/// A new PDF made of these pages.
string makePdf(const vector<Page>& pages, const string& title);
/// Writes on top of the pages of a PDF without changing what is on them.
string writeOnPdf(const string& pdf, const vector<Page>& pages);
/// The filled form of 2015.
string oldFormPdf(const Filing& f);

/// The values as an Excel file, one line per box.
string valuesBook(const Filing& f);

} // namespace aoc
