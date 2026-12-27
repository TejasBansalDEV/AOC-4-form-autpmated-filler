#pragma once
#include "../core/base.h"

namespace aoc {

struct PdfObj;
using PdfDict = std::map<string, PdfObj, std::less<>>;

struct PdfObj {
    enum Kind { Null, Bool, Number, Text, Name, List, Dict, Ref } kind = Null;
    double number = 0;           // also the object number of a reference
    string text;                 // a string or a name
    std::shared_ptr<vector<PdfObj>> list;
    std::shared_ptr<PdfDict> dict;
    bool stream = false;
    size_t from = 0, length = 0; // where the data of a stream stands
    int owner = 0, gen = 0;      // needed to unlock strings and streams

    bool isName(string_view n) const { return kind == Name && text == n; }
};

/// A word on a page. Points, with the top left corner of the upright page as 0,0.
struct PdfWord { string text; double left, right, top, bottom, base, size; };
struct PdfRect { double x0, y0, x1, y1; };

struct PdfPage {
    double width = 0, height = 0;
    vector<PdfWord> words;
    vector<PdfRect> dots;   // small filled circles: a chosen radio button
    vector<PdfRect> lines;  // thin lines of boxes and tables
    double images = 0;      // share of the page covered by pictures
    /// Whether there is enough text to read, or the page is a picture.
    bool scanned() const;
};

/// Reads PDF files without any other program. Files locked only against editing can be read.
class PdfFile {
public:
    explicit PdfFile(string bytes);
    int pageCount() const { return (int)pages.size(); }
    PdfPage page(int index);
    static bool looksLike(string_view s) { return s.substr(0, 1024).find("%PDF-") != string_view::npos; }

    // For writing on top of a page.
    const string& bytes() const { return data; }
    int pageObject(int index) const { return pages.at(index); }
    PdfObj object(int number);
    PdfObj resolve(const PdfObj& o);
    PdfObj at(const PdfObj& dict, string_view key);
    PdfObj inherited(int index, string_view key);
    string streamData(const PdfObj& o);
    int nextNumber() const { return size; }
    size_t lastXref() const { return startXref; }
    PdfObj trailer;

private:
    struct Place { char kind = 0; size_t at = 0; int index = 0; int gen = 0; }; // n in the file, c inside an object stream
    string data;
    std::map<int, Place> table;
    std::map<int, PdfObj> cache;
    std::map<int, vector<std::pair<int, PdfObj>>> packs;
    std::set<int> busy;
    vector<int> pages;
    int size = 0;
    size_t startXref = 0;
    string fileKey;
    int cryptVersion = 0;
    bool aes = false;

    bool readTables();
    bool readTable(size_t at);
    void rebuild();
    void unlock();
    void walk(const PdfObj& node, std::set<int>& seen, int depth);
    string decrypt(const string& s, int owner, int gen) const;
    void decryptAll(PdfObj& o, int owner, int gen) const;
    string filter(string s, const PdfObj& o);
    friend struct PdfPainter;
};

} // namespace aoc
