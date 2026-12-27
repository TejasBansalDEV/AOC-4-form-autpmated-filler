#pragma once
#include "book.h"
#include "pdf.h"

namespace aoc {

/// A piece of text on a line. In a spreadsheet left and right are the column number.
struct Tok {
    string text;
    double left = 0, right = 0;
    optional<Dec> number;
    bool bold = false;
    double mid() const { return (left + right) / 2; }
};

struct Line {
    int page = 0;
    string where; // "Page 3" or the name of the sheet
    vector<Tok> toks;
    double indent = 0;
    string text() const;
};

/// A word found by text recognition or in a PDF.
struct Seen { string text; double left, right, mid, height; };

/// Puts words that stand at the same height into one line, and words that stand close together into one piece.
vector<Line> linesOf(vector<Seen> words, int page);
vector<Line> linesOf(const PdfPage& page, int number);
vector<Line> linesOf(const Book& book);

/// When a page prints paise, a figure without them has probably lost its decimal point and would be 100 times too big.
/// Such figures are taken out, so the person types them in. Returns how many.
int dropUnsure(vector<Line>& lines);
/// Zeros are often read as the letter o.
string fixDigits(const string& s);

} // namespace aoc
