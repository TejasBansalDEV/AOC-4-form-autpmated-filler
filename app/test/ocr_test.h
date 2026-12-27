#pragma once
#include "../core/base.h"

/// Draws the accounts as a picture and reads them back. Only Windows can do this.
void ocrTest(const aoc::string& work, const aoc::vector<aoc::vector<aoc::string>>& accounts, const std::function<void(bool, const aoc::string&)>& check);
