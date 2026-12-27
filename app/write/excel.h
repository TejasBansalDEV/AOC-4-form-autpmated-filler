#pragma once
#include "../core/filing.h"
#include "../read/book.h"

namespace aoc {

/// Where one form value goes in an Excel file of MCA.
struct Place { string key, label, value, sheet, cell, now; bool saved = false; };
struct FillResult { int written = 0; vector<string> skipped; };

/// The same layout gives the same id, whichever company it was downloaded for.
string layoutId(const Book& book);
/// Lines up the labels in the file with the form, in order, so repeated labels such as "Basic" land in the right place.
vector<Place> suggestPlaces(const Book& book, const Filing& f, const Store::Map& saved);
/// What stands in a cell now.
string cellNow(const Book& book, const string& sheet, const string& cell);
/// Writes the values into a copy of the file and reads the copy again to make sure.
FillResult fillBook(const string& source, const string& target, const vector<Place>& places);

/// Changes only the listed cells of an .xlsx file. Everything else stays byte for byte.
struct NewValue { string text; optional<Dec> number; optional<Date> date; };
string patchBook(const string& bytes, const std::map<string, std::map<std::pair<int, int>, NewValue>>& bySheet);

/// One box to type on the website, in form order. Totals are there to compare.
struct WebItem { string section, label, key, value; bool total = false; };
vector<WebItem> forWebsite(const Filing& f);

} // namespace aoc
