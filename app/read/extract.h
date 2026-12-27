#pragma once
#include "lines.h"
#include "../core/filing.h"

namespace aoc {

/// A line of figures found in a file, with the row of the form it should go to.
struct Found {
    string label, where, hint;
    string group;                 // the Tally group, or the note it was found in
    string target;                // key of a form row; empty when it is not used
    optional<Dec> cy, py;
    bool credit = false;          // credit is positive: turn the sign for heads that are debit
    bool scanned = false;
    bool minor = false;           // only of interest when the person wants to see everything
    bool plain = false;           // already in rupees, or a number that has no unit
};

/// One answer found in a file, such as the CIN.
struct Fact {
    string key, value, where, hint;
    bool scanned = false, use = true;
};

/// What one file gave.
struct FoundSet {
    string source;                // the name of the file
    string kind;                  // what the file was taken for, in words
    bool ledgers = false;         // rows are ledgers: several can go to one head
    bool addProfit = false;       // a trial balance keeps this year's profit out of reserves
    bool filed = false;           // a filed AOC-4
    bool asksStock = false;       // a trial balance without the stock of the last day
    optional<Dec> stock;          // that stock, typed in by the person
    int64_t unit = 1;             // 100000 when the document is in lakhs
    optional<Date> to;            // the last day of the current year in the document
    vector<Found> rows;
    vector<Fact> facts;
    vector<string> notes;
    bool agrees = false;          // the figures add up to the totals printed in the document
};

/// Reads any supported file. Pages that are pictures go through scan, which can be empty.
using ScanPage = std::function<vector<Seen>(const string& path, int page)>;
FoundSet readAccounts(const string& path, const ScanPage& scan = nullptr);
/// A table or a Tally file as text: XML, JSON, HTML, or columns with commas or tabs between them.
FoundSet readCopied(const string& bytes, const string& name);
/// Lines from anywhere: a file, a scan or the clipboard.
FoundSet fromLines(const vector<Line>& lines, const string& source, bool scanned);
bool canImport(const string& path);
extern const char* const importTypes;

/// The unit that a line of a document announces, such as "Rs. in lakhs". 1 when there is none.
int64_t unitIn(string_view line, bool* said = nullptr);
/// Best form row for a label. part is bs, pl or empty; ctx is the heading above it.
string matchRow(const string& normalLabel, const string& ctx, const string& part, double* score = nullptr);

/// Company details, signatures and dates printed in accounts.
void readFacts(const vector<Line>& lines, FoundSet& set, bool scanned);

/// Suggests a head for a ledger from its Tally group first, then from its name.
string guessHead(const string& name, const string& group, optional<Dec> credit, string* hint = nullptr);
bool knownGroup(const string& group);
/// A ledger balance. Credit is positive.
struct Ledger { string name, group; optional<Dec> cy, py; double indent = 0; bool bold = false; };
/// Leaves out groups whose figure is the sum of the lines below them, and gives every ledger its group.
/// With flat set there are no groups: every line counts.
vector<Ledger> onlyLedgers(const vector<Ledger>& rows, bool flat = false);
/// Turns ledgers into rows. Parties of one group are put together.
void addLedgers(FoundSet& set, const vector<Ledger>& ledgers, const Store::Map& remembered = {});

/// Tally files: reports and masters saved as XML or JSON.
bool isTally(const string& text);
FoundSet readTally(const string& text, const string& source);
/// The question sent to a TallyPrime that is open on this computer, and what it answered.
string tallyRequest(const string& company, const Date& from, const Date& to);
vector<Ledger> tallyAnswer(const string& xml);

/// A filed Form AOC-4 in the layout of 2025. Nothing when the PDF is something else.
bool isFiledForm(const vector<Line>& firstPage);
FoundSet readFiledForm(PdfFile& pdf, const string& source);

struct Applied { int figures = 0, details = 0; bool lastYear = false; vector<string> notes; };
/// Copies what was found into the filing. Rows with the same target are added together.
/// Accounts of the year before go to the previous year of the filing.
Applied apply(const FoundSet& set, Filing& f, bool replace = true);
/// Clears targets that an earlier file already gives.
void withoutRepeats(vector<FoundSet>& sets);

} // namespace aoc
