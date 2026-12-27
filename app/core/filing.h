#pragma once
#include "form.h"

namespace aoc {

/// One company's AOC-4 for one financial year. Saved in the same format as version 1, so old filings open.
struct Filing {
    string id, status = "Draft", srn;
    int64_t updated = 0; // milliseconds since 1970
    std::map<string, string, std::less<>> values;
    std::map<string, string, std::less<>> sources; // where each figure came from
    std::map<string, string, std::less<>> stated;  // totals printed in the source document
    std::set<string, std::less<>> unconfirmed;     // read from a scan and not compared yet

    static const vector<string>& statuses();

    Filing();
    string company() const;
    string year() const;
    string get(string_view key) const;
    void set(const string& key, const string& value, const string& source = "");
    optional<Date> date(string_view key) const { return dates::parse(get(key)); }
    /// Value of a cell, with totals worked out. Nothing when nothing was entered.
    optional<Dec> amount(const string& cellKey) const;
    Dec zero(const string& cellKey) const { return amount(cellKey).value_or(0); }
    /// Text to put in the form for a cell.
    string output(const string& cellKey) const;
    bool applies(const Row& r) const { return r.ifKey.empty() || get(r.ifKey) == r.ifValue; }
    bool isEmpty() const;

    /// Starts next year's filing: company details stay, this year's figures become last year's.
    Filing nextYear() const;
    /// Fills empty boxes whose value follows from other boxes. Returns the keys that were filled.
    vector<string> workOut();
    vector<string> emptyAmounts() const;

    string toJson() const;
    static Filing fromJson(const string& text);
};

/// The folder that holds all filings and choices.
class Store {
public:
    string root;
    vector<string> unreadable;

    explicit Store(const string& root);
    vector<Filing> all();
    void save(Filing& f);
    /// Removed filings go to a folder and are not destroyed.
    void remove(const Filing& f);

    using Map = std::map<string, string>;
    Map ledgers(const Filing& f) const { return load("ledgers", who(f)); }
    void saveLedgers(const Filing& f, const Map& m) const { store("ledgers", who(f), m); }
    Map cells(const string& id) const { return load("templates", id); }
    void saveCells(const string& id, const Map& m) const { store("templates", id, m); }
    string option(const string& name) const;
    void setOption(const string& name, const string& value) const;

    void backup(const string& zipPath) const;
    /// Adds what is in a backup. A filing that is newer here is kept. Returns how many came in.
    int restore(const string& zipPath);

private:
    static string who(const Filing& f);
    Map load(const string& folder, const string& name) const;
    void store(const string& folder, const string& name, const Map& m) const;
};

/// A file name without characters that Windows refuses.
string fileNameFor(const Filing& f, const string& ending);

} // namespace aoc
