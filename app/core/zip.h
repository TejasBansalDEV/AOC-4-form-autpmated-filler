#pragma once
#include "base.h"

namespace aoc {

/// Undoes "deflate". raw is without the zlib header. With partial set, whatever could be read is returned.
string inflate(string_view data, bool raw, bool partial = false, size_t limit = 512u << 20);
string deflate(string_view data, bool raw);

/// A zip file held in memory: .xlsx, .ods, .docx and our own backups.
class Zip {
public:
    struct Entry { string name; int method = 0; uint32_t crc = 0; uint32_t size = 0; uint32_t packed = 0; uint32_t at = 0; uint16_t time = 0, date = 0; uint32_t outer = 0; };
    vector<Entry> entries;

    static bool looksLike(string_view s) { return starts(s, "PK\x03\x04"); }
    explicit Zip(string bytes);
    const Entry* find(string_view name) const;
    bool contains(string_view name) const { return find(name) != nullptr; }
    string read(string_view name) const;
    string read(const Entry& e) const;

    /// A new zip where some parts are replaced. Everything else is copied without unpacking it.
    string with(const std::map<string, string>& changed) const;
    static string make(const vector<std::pair<string, string>>& parts);

private:
    string data;
};

} // namespace aoc
