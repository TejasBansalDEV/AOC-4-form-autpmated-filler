#include "zip.h"

#include <algorithm>
#include <zlib.h>

namespace aoc {

string inflate(string_view data, bool raw, bool partial, size_t limit) {
    z_stream z = {};
    if (inflateInit2(&z, raw ? -15 : 15) != Z_OK) throw Fail("Not enough memory.");
    z.next_in = (Bytef*)data.data();
    z.avail_in = (uInt)data.size();
    string out;
    char buf[65536];
    int r;
    do {
        z.next_out = (Bytef*)buf;
        z.avail_out = sizeof buf;
        r = ::inflate(&z, Z_NO_FLUSH);
        out.append(buf, sizeof buf - z.avail_out);
        if (out.size() > limit) { inflateEnd(&z); throw Fail("The file unpacks to more than this program will read."); }
    } while (r == Z_OK && (z.avail_in > 0 || z.avail_out == 0));
    inflateEnd(&z);
    if (r != Z_STREAM_END && !partial) throw Fail("The file is damaged and cannot be unpacked.");
    return out;
}

string deflate(string_view data, bool raw) {
    z_stream z = {};
    if (deflateInit2(&z, 9, Z_DEFLATED, raw ? -15 : 15, 9, Z_DEFAULT_STRATEGY) != Z_OK) throw Fail("Not enough memory.");
    string out(deflateBound(&z, (uLong)data.size()), 0);
    z.next_in = (Bytef*)data.data();
    z.avail_in = (uInt)data.size();
    z.next_out = (Bytef*)&out[0];
    z.avail_out = (uInt)out.size();
    ::deflate(&z, Z_FINISH);
    out.resize(z.total_out);
    deflateEnd(&z);
    return out;
}

static uint16_t u16(const string& s, size_t at) { return at + 2 <= s.size() ? (uint16_t)((unsigned char)s[at] | (unsigned char)s[at + 1] << 8) : 0; }
static uint32_t u32(const string& s, size_t at) { return u16(s, at) | (uint32_t)u16(s, at + 2) << 16; }
static void p16(string& s, uint32_t v) { s += (char)v; s += (char)(v >> 8); }
static void p32(string& s, uint32_t v) { p16(s, v); p16(s, v >> 16); }

Zip::Zip(string bytes) : data(std::move(bytes)) {
    size_t end = string::npos;
    for (size_t i = data.size() >= 22 ? data.size() - 22 : 0, stop = i > 65557 ? i - 65557 : 0;; i--) {
        if (u32(data, i) == 0x06054b50) { end = i; break; }
        if (i <= stop) break;
    }
    if (end == string::npos) throw Fail("The file is damaged or not complete.");
    size_t n = u16(data, end + 10), at = u32(data, end + 16);
    for (size_t i = 0; i < n; i++) {
        if (at + 46 > data.size() || u32(data, at) != 0x02014b50) throw Fail("The file is damaged or not complete.");
        Entry e;
        e.outer = u32(data, at + 38);
        e.method = u16(data, at + 10);
        e.time = u16(data, at + 12);
        e.date = u16(data, at + 14);
        e.crc = u32(data, at + 16);
        e.packed = u32(data, at + 20);
        e.size = u32(data, at + 24);
        size_t name = u16(data, at + 28), extra = u16(data, at + 30), note = u16(data, at + 32), local = u32(data, at + 42);
        if (at + 46 + name > data.size()) throw Fail("The file is damaged or not complete.");
        e.name = replaceAll(data.substr(at + 46, name), "\\", "/");
        if (u32(data, local) != 0x04034b50) throw Fail("The file is damaged or not complete.");
        e.at = (uint32_t)(local + 30 + u16(data, local + 26) + u16(data, local + 28));
        if ((uint64_t)e.at + e.packed > data.size()) throw Fail("The file is damaged or not complete.");
        entries.push_back(e);
        at += 46 + name + extra + note;
    }
}

const Zip::Entry* Zip::find(string_view name) const {
    for (const Entry& e : entries) if (e.name == name) return &e;
    string low = lower(name);
    for (const Entry& e : entries) if (lower(e.name) == low) return &e;
    return nullptr;
}

string Zip::read(const Entry& e) const {
    string_view packed = string_view(data).substr(e.at, e.packed);
    string s;
    if (e.method == 0) s = string(packed);
    else if (e.method == 8) s = inflate(packed, true);
    else throw Fail("The file is packed in a way this program cannot read.");
    if (crc32(0, (const Bytef*)s.data(), (uInt)s.size()) != e.crc) throw Fail("The file is damaged: " + e.name + " does not match its checksum.");
    return s;
}

string Zip::read(string_view name) const {
    const Entry* e = find(name);
    if (!e) throw Fail("The file is damaged: " + string(name) + " is missing.");
    return read(*e);
}

static string build(vector<Zip::Entry>& list, const std::function<string_view(size_t)>& packed) {
    string out, dir;
    for (size_t i = 0; i < list.size(); i++) {
        Zip::Entry& e = list[i];
        string_view body = packed(i);
        uint32_t at = (uint32_t)out.size();
        auto common = [&](string& s) { p16(s, 20); p16(s, 0x800); p16(s, e.method); p16(s, e.time); p16(s, e.date); p32(s, e.crc); p32(s, (uint32_t)body.size()); p32(s, e.size); p16(s, (uint32_t)e.name.size()); p16(s, 0); };
        p32(out, 0x04034b50);
        common(out);
        out += e.name;
        out += body;
        p32(dir, 0x02014b50);
        p16(dir, 20);
        common(dir);
        p16(dir, 0);
        p16(dir, 0);
        p16(dir, 0);
        p32(dir, e.outer);
        p32(dir, at);
        dir += e.name;
    }
    uint32_t start = (uint32_t)out.size();
    out += dir;
    p32(out, 0x06054b50);
    p32(out, 0);
    p16(out, (uint32_t)list.size());
    p16(out, (uint32_t)list.size());
    p32(out, (uint32_t)dir.size());
    p32(out, start);
    p16(out, 0);
    return out;
}

static Zip::Entry pack(const string& name, const string& text, string& body) {
    Zip::Entry e;
    e.name = name;
    e.size = (uint32_t)text.size();
    e.crc = (uint32_t)crc32(0, (const Bytef*)text.data(), (uInt)text.size());
    body = deflate(text, true);
    e.method = 8;
    Date d = dates::today();
    e.date = (uint16_t)((d.y - 1980) << 9 | d.m << 5 | d.d);
    return e;
}

string Zip::with(const std::map<string, string>& changed) const {
    vector<Entry> list = entries;
    vector<string> bodies(list.size());
    for (size_t i = 0; i < list.size(); i++) {
        auto hit = changed.find(list[i].name);
        if (hit == changed.end()) continue;
        uint32_t outer = list[i].outer;
        list[i] = pack(list[i].name, hit->second, bodies[i]);
        list[i].outer = outer;
    }
    return build(list, [&](size_t i) { return changed.count(list[i].name) ? string_view(bodies[i]) : string_view(data).substr(entries[i].at, entries[i].packed); });
}

string Zip::make(const vector<std::pair<string, string>>& parts) {
    vector<Entry> list;
    vector<string> bodies(parts.size());
    for (size_t i = 0; i < parts.size(); i++) list.push_back(pack(parts[i].first, parts[i].second, bodies[i]));
    return build(list, [&](size_t i) { return string_view(bodies[i]); });
}

} // namespace aoc
