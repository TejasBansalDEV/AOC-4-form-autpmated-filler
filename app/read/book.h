#pragma once
#include "../core/base.h"
#include <array>

namespace aoc {

struct Cell {
    string text;
    optional<Dec> number;
    bool formula = false, date = false, locked = true, bold = false;
    int indent = 0;
};

struct Sheet {
    using Area = std::array<int, 4>; // first row, first column, last row, last column
    string name, part;
    bool guarded = false; // protected: only unlocked cells may change
    bool hidden = false;
    std::map<std::pair<int, int>, Cell> cells; // row and column, both from 1
    vector<Area> merges;

    const Cell* at(int row, int col) const { auto i = cells.find({ row, col }); return i == cells.end() ? nullptr : &i->second; }
    const Area* mergeAt(int row, int col) const { for (auto& m : merges) if (row >= m[0] && row <= m[2] && col >= m[1] && col <= m[3]) return &m; return nullptr; }
};

/// Any file made of tables: .xlsx, .xlsm, .xls, .ods, .csv, .txt, .html and .docx.
struct Book {
    vector<Sheet> sheets;
    bool date1904 = false;

    /// Goes by what is inside the file, not by its name: an .xls file is often HTML or XML.
    static Book read(const string& bytes, const string& name);
};

string colName(int col);
bool parseRef(string_view s, int& row, int& col);

Book readXlsx(const string& bytes);
Book readXls(const string& bytes);
Book readOds(const string& bytes);
Book readDocx(const string& bytes);
Book readCsv(const string& text, const string& name);
Book readHtml(const string& text);
Book readXmlSheet(const string& text); // "XML Spreadsheet 2003"
bool isOldOffice(string_view bytes);

/// A day number of Excel as a date.
Date excelDate(double serial, bool date1904);
double excelSerial(const Date& d, bool date1904);

} // namespace aoc
