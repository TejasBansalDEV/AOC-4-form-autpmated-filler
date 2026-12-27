#pragma once
#include "../core/base.h"

/// Character tables for fonts inside PDF files.
namespace aoc::glyphs {
uint32_t macRoman(unsigned char c);
uint32_t standard(unsigned char c);
/// Text for a glyph name such as "comma", "fi" or "uni20B9".
string text(const string& name);
/// Width of a letter in Helvetica, in thousandths.
int helvetica(unsigned char winAnsi, bool bold);
}
