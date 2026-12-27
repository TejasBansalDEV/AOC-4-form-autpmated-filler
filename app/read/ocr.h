#pragma once
#include "extract.h"
#include "lines.h"

namespace aoc {

/// Reads pages that are pictures with the text recognition that is part of Windows 10 and 11. Empty when this Windows has none.
ScanPage windowsScanner();
/// Where a comma stood between two digits: the pieces left and right of x belong to one number.
struct Joint { double x, top, bottom; };
/// The recogniser drops numbers written with Indian commas: 4,65,321 comes back as nothing or in pieces, 465321 is read.
/// This takes the commas between digits out of the picture and moves the digits together. Decimal points stay.
vector<Joint> closeCommas(vector<uint8_t>& gray, int width, int height);
/// Puts numbers together that came back in pieces. A number with a piece missing becomes "?", because a wrong figure is worse than none.
vector<Seen> joinPieces(vector<Seen> words, const vector<Joint>& joints);
/// Levels the lines of a page that lay crooked in the scanner, so that both columns of figures stay with their row. Returns the slope.
double straighten(vector<Seen>& words);

} // namespace aoc
