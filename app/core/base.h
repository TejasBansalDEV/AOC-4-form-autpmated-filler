// Small helpers used everywhere. All text is UTF-8; amounts are whole numbers of 1/10000 rupee.
#pragma once
#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace aoc {

using std::optional;
using std::string;
using std::string_view;
using std::vector;

/// An error whose text can be shown to the user as it is.
struct Fail : std::runtime_error { using std::runtime_error::runtime_error; };

// Text
inline bool isSpace(char c) { return c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == '\f' || c == '\v'; }
inline bool isDigit(char c) { return c >= '0' && c <= '9'; }
inline bool isAlpha(char c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z'); }
inline bool isAlnum(char c) { return isDigit(c) || isAlpha(c); }
string lower(string_view s);
string upper(string_view s);
string trim(string_view s);
/// Turns every run of white space into one space and trims the ends.
string squeeze(string_view s);
bool starts(string_view s, string_view with);
bool ends(string_view s, string_view with);
bool has(string_view s, string_view part);
vector<string> split(string_view s, char at);
string join(const vector<string>& parts, string_view with);
string replaceAll(string s, string_view from, string_view to);
void appendUtf8(string& out, uint32_t code);
/// Reads one character and moves on. Broken bytes come back as U+FFFD.
uint32_t nextChar(string_view s, size_t& at);
bool validUtf8(string_view s);
/// Makes UTF-8 out of a text file: UTF-8 with or without a mark, UTF-16, or Windows-1252.
string decodeText(const string& bytes);
string fromUtf16(const string& bytes, bool bigEndian);
std::u16string toUtf16(string_view s);
string fromUtf16(const std::u16string& s);
uint32_t cp1252(unsigned char c);
/// Keeps only characters that XML allows.
string cleanXml(string_view s);
string escapeXml(string_view s);

// Labels
/// Lower case words without numbering such as "(a)", note references and punctuation.
string normal(string_view s);
/// 1 for the same words, 0 for nothing in common.
double alike(const string& a, const string& b);

// Amounts
using Dec = int64_t;
constexpr Dec One = 10000;
namespace num {
/// Reads 1,23,456.00, (500), 500 Dr, and a dash as zero. Nothing for anything else.
optional<Dec> parse(string_view text);
/// Plain text used in saved files and in the MCA form: 1234567 or 1234567.5.
string raw(Dec v);
/// Two decimals, the way the MCA form prints its totals: 1234567.50.
string two(Dec v);
/// Indian grouping for the screen: 12,34,567.
string show(Dec v);
optional<Dec> fromDouble(double v);
double toDouble(Dec v);
/// a x b without losing digits; nothing when the result does not fit.
optional<Dec> times(Dec a, int64_t whole);
}

// Dates
struct Date {
    int y = 0, m = 0, d = 0;
    bool operator==(const Date& o) const { return y == o.y && m == o.m && d == o.d; }
    bool operator!=(const Date& o) const { return !(*this == o); }
    bool operator<(const Date& o) const { return y != o.y ? y < o.y : m != o.m ? m < o.m : d < o.d; }
    bool operator>(const Date& o) const { return o < *this; }
    bool operator<=(const Date& o) const { return !(o < *this); }
    bool operator>=(const Date& o) const { return !(*this < o); }
};
namespace dates {
bool valid(const Date& d);
optional<Date> parse(string_view s);
/// Finds dates such as 31/03/2025, 31st March, 2025 and March 31, 2025 anywhere in a line.
vector<Date> find(string_view s);
string show(const Date& d);
int64_t days(const Date& d);
Date fromDays(int64_t n);
Date addDays(const Date& d, int n);
Date addMonths(const Date& d, int n);
Date today();
}

// Files. Paths are UTF-8.
string readFile(const string& path);
void writeFile(const string& path, const string& bytes);
/// Writes beside the target first, so a crash never leaves half a file.
void writeSafely(const string& path, const string& bytes);
bool samePath(const string& a, const string& b);
bool fileExists(const string& path);
bool folderExists(const string& path);
void makeFolder(const string& path);
void removeFile(const string& path);
void moveFile(const string& from, const string& to);
vector<string> filesIn(const string& folder, const string& extension);
string baseName(const string& path);
string folderOf(const string& path);
/// With the dot and in lower case: ".pdf".
string extension(const string& path);
string joinPath(const string& a, const string& b);
/// Seconds since 1970, or 0 when the file is not there.
int64_t fileTime(const string& path);
int64_t nowMillis();
string randomId();

/// A file packed inside the program.
string resource(const string& name);

} // namespace aoc
