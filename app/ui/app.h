#pragma once
#include "surface.h"
#include "system.h"
#include "../core/check.h"
#include "../write/excel.h"

#include <atomic>

namespace aoc::ui {

/// A list to choose from, with a box to search in when it is long.
class Picker : public Surface {
public:
    struct Entry { string id, text, group; };
    std::function<void(const string&)> pick;
    bool show(HWND owner, RECT under, vector<Entry> entries, const string& now, double width);
    void search(const string& text) { filter = text; at = -1; refresh(); }
    int count() const { return (int)shown.size(); }
    void choose(int i);

protected:
    void layout() override;
    LRESULT handle(UINT m, WPARAM w, LPARAM l) override;
    bool key(WPARAM code, bool ctrl, bool shift) override;
    bool takesKeys(WPARAM code) const override { return code == VK_UP || code == VK_DOWN || code == VK_RETURN || code == VK_ESCAPE; }

private:
    HWND parent = nullptr;
    vector<Entry> entries;
    vector<int> shown;
    string filter, now;
    int at = -1;
    bool closing = false;
};

/// A small window over the browser. F8 types the shown value into the field that has the cursor.
class Helper : public Surface {
public:
    bool show(HWND owner, const Filing& f, bool listen);
    /// The first F8 in any other window only names that window, so a value cannot land in the wrong program by accident.
    bool mayType(HWND front);
    void move(int by);
    int position() const { return at; }
    int count() const { return (int)items.size(); }

protected:
    void layout() override;
    LRESULT handle(UINT m, WPARAM w, LPARAM l) override;

private:
    void choose();
    void done(const string& what);
    vector<WebItem> every, items;
    int at = 0;
    bool tab = false, noZeros = false;
    string last;
    HWND into = nullptr;
    std::unique_ptr<Picker> picker;
};

class App : public Surface {
public:
    explicit App(const string& folder);
    bool start(bool visible = true);

    enum PageId { Home, Import, Part, Check, Out, Cells };
    // What the buttons do. The test of the windows uses these too.
    void go(PageId page, const string& section = "");
    void openFiling(const string& id);
    void newFiling();
    /// Files from outside: dropped, pasted or given on the command line
    void takeFiles(const vector<string>& paths);
    void readFiles(const vector<string>& paths);
    void readClipboard();
    void readOpenTally();
    void useFigures(bool nextYear = false);
    void discardFigures();
    void savePdf(const string& path, bool old);
    void saveValues(const string& path);
    void openTemplate(const string& path);
    void fillTemplate(const string& path);
    void setValue(const string& key, const string& value);
    void setDark(bool dark);
    bool busy() const { return job != nullptr; }
    Filing* filing() { return current >= 0 ? &filings[(size_t)current] : nullptr; }
    size_t filingCount() const { return filings.size(); }
    const vector<Issue>& points() const { return issues; }
    struct Loaded { string path, error; FoundSet set; bool all = false; };
    vector<Loaded>& found() { return loaded; }
    Picker* openPicker() const { return picker.get(); }
    Helper* openHelper() const { return helper.get(); }
    void openHelperNow(bool listen);
    void goHome();
    void saveNow();

protected:
    void layout() override;
    LRESULT handle(UINT m, WPARAM w, LPARAM l) override;
    bool key(WPARAM code, bool ctrl, bool shift) override;
    void focusMoved() override;
    void overlay(Canvas& c) override;

private:
    Store store;
    vector<Filing> filings;
    int current = -1;
    PageId page = Home;
    string part = "company", searched, only;
    vector<Issue> issues;
    bool dirty = false, reasons = false, dropping = false;
    string savedAt, note;                   // the line at the bottom
    std::map<string, std::pair<int, string>> summaries; // errors and due date of each filing on the first page

    // Import
    struct Job { std::atomic<bool> stop{ false }; int left = 0; string what; };
    std::shared_ptr<Job> job;
    vector<Loaded> loaded;
    vector<Recent> recent;
    optional<string> tally;                 // company that is open in TallyPrime
    optional<Filing> before;                // to take the last import back

    // MCA's Excel file
    string templatePath, templateId;
    vector<Place> places;
    bool missingOnly = false;

    vector<Page> preview;
    std::unique_ptr<Picker> picker;
    std::unique_ptr<Helper> helper;

    void topBar();
    void side();
    void home();
    void importPage();
    double loadedCard(size_t i, double x, double y, double w);
    void section();
    void checkPage();
    void outPage();
    void cellsPage();
    void bottom(double height);
    double field(const Row& r, const Col& c, double x, double y, double w, int lines = 1);
    double wideness() const;
    void touched();
    void recount();
    void pick(const string& widget, vector<Picker::Entry> entries, const string& now, double width, std::function<void(const string&)> chosen);
    void pickTarget(size_t set, size_t row, const string& widget);
    void goTo(const string& key);
    string sourceOf(const string& key) const;
    int errorsIn(const string& section) const;
};

} // namespace aoc::ui
