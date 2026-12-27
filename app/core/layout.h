#pragma once
#include "form.h"

namespace aoc {

/// One element of the printed form, from v3.txt.
struct Piece {
    enum Kind { Rule, Seg, Text, Box, Wide, YesNo, YesNoNa, Pick, List, Pair, Grid, Year, YearRow, Single, SingleRow, Matrix, MatrixRow, End, Declare } kind;
    string key, key2;
    string label, label2;      // without the marks for bold, indent and small print
    string small;              // the small print under the label
    string no;                 // number in the first column of a table
    bool bold = false, numbered = false;
    int indent = 0;
    string mode;               // date or period: what stands in the heading of a table with two years
    vector<string> options, heads;
    vector<double> widths;
};

const vector<Piece>& formLayout();

} // namespace aoc
