#pragma once
#include "extract.h"

namespace aoc {

/// Reads pages that are pictures with the text recognition that is part of Windows 10 and 11. Empty when this Windows has none.
ScanPage windowsScanner();
/// The recogniser drops any number written with Indian commas: 4,65,321 comes back as nothing, 465321 is read.
/// This wipes the commas that sit between two digits out of the picture. Decimal points stay.
int eraseCommas(vector<uint8_t>& gray, int width, int height);

} // namespace aoc
