#ifndef _WIN32
#include "ocr_test.h"
#include <cstdio>
void ocrTest(const aoc::string&, const aoc::vector<aoc::vector<aoc::string>>&, const std::function<void(bool, const aoc::string&)>&) { puts("  skipped: only Windows reads scans"); }
#endif
