#include "form.h"

namespace aoc {

bool Row::zeroIfNone(const Col& c) const {
    static const std::set<string> free = { "company", "other", "misc", "files", "old" };
    return c.number() && !isTotal() && !entry && !may && ifKey.empty() && !free.count(section->id);
}

const Form& Form::get() {
    static const Form form(resource("aoc4.txt"));
    return form;
}

static vector<Col> columns(const string& spec) {
    vector<Col> r;
    for (const string& s : split(spec, ',')) { auto p = split(s, ':'); r.push_back({ p.at(0), p.at(1), p.at(2) }); }
    return r;
}

static void flags(Row& r, const string& text) {
    for (const string& f : split(text, ';')) {
        if (f.empty()) continue;
        if (f == "req") r.required = true;
        else if (f == "neg") r.negative = true;
        else if (f == "auto") r.automatic = true;
        else if (f == "may") r.may = true;
        else if (f == "cr" || f == "dr") r.nature = f;
        else if (starts(f, "ctx=")) r.ctx = f.substr(4);
        else if (starts(f, "sum=")) {
            string key;
            int sign = 1;
            for (char c : f.substr(4) + "+") {
                if (c != '+' && c != '-') { key += c; continue; }
                r.sum.emplace_back(sign, key);
                key.clear();
                sign = c == '-' ? -1 : 1;
            }
        }
        else if (starts(f, "opt=")) for (const string& o : split(f.substr(4), '/')) r.options.push_back(replaceAll(o, "~", "/"));
        else if (starts(f, "if=")) { size_t c = f.find(':'); r.ifKey = f.substr(3, c - 3); r.ifValue = f.substr(c + 1); }
        else throw Fail("Unknown flag in the form definition: " + f);
    }
}

Form::Form(const string& text) {
    Section* sec = nullptr;
    string heading, matrix;
    vector<Col> matrixCols;
    auto add = [&](std::unique_ptr<Row> row) {
        row->section = sec;
        Row* r = row.get();
        rows.push_back(std::move(row));
        sec->items.push_back({ "", "", r });
        sec->rows.push_back(r);
        if (!byKey.emplace(r->key, r).second) throw Fail("Twice in the form definition: " + r->key);
        for (size_t i = 0; i < r->cols.size(); i++) cells.emplace(r->cellKey(r->cols[i]), std::make_pair(r, (int)i));
    };
    for (const string& raw : split(text, '\n')) {
        string line = trim(raw);
        if (line.empty() || line[0] == '#') continue;
        vector<string> p = split(line, '|');
        if (p[0] == "S") {
            sections.push_back(std::make_unique<Section>());
            sec = sections.back().get();
            sec->id = p.at(1);
            sec->title = p.at(2);
            heading.clear();
        } else if (p[0] == "H") { heading = p.at(1); sec->items.push_back({ heading, "", nullptr }); }
        else if (p[0] == "N") sec->items.push_back({ "", p.at(1), nullptr });
        else if (p[0] == "F" || p[0] == "Y") {
            auto r = std::make_unique<Row>();
            r->key = p.at(1);
            r->no = p.at(2);
            r->label = p.at(3);
            r->type = p.at(4);
            if (p.size() > 5) flags(*r, p[5]);
            if (p.size() > 6) r->aliases = split(p[6], ';');
            if (p[0] == "F") r->cols.push_back({ "", "", r->type });
            else {
                r->cols = { { "cy", "Current year", r->type }, { "py", "Previous year", r->type } };
                if (!r->isTotal()) r->cols.push_back({ "why", "Reason for change", "text" });
                if (sec->id == "breakup" || sec->id == "pldetail") r->group = heading;
            }
            add(std::move(r));
        } else if (p[0] == "G") {
            sec->items.push_back({ p.at(3), "", nullptr });
            for (int i = 1; i <= std::stoi(p.at(4)); i++) {
                auto r = std::make_unique<Row>();
                r->key = p.at(1) + "." + std::to_string(i);
                r->no = i == 1 ? p.at(2) : "";
                r->label = "Entry " + std::to_string(i);
                r->group = p.at(3);
                r->type = "grid";
                r->entry = true;
                r->cols = columns(p.at(5));
                add(std::move(r));
            }
        } else if (p[0] == "M") {
            matrix = p.at(3);
            matrixCols = columns(p.at(4));
            sec->items.push_back({ matrix, "", nullptr });
        } else if (p[0] == "R") {
            auto r = std::make_unique<Row>();
            r->key = p.at(1);
            r->no = p.at(2);
            r->label = p.at(3);
            r->group = matrix;
            r->type = "grid";
            r->cols = matrixCols;
            if (p.size() > 4) flags(*r, p[4]);
            add(std::move(r));
        } else throw Fail("Bad line in the form definition: " + line);
    }
}

const Row* Form::row(string_view key) const { auto h = byKey.find(key); return h == byKey.end() ? nullptr : h->second; }

const Row* Form::find(string_view cellKey, const Col** col) const {
    auto h = cells.find(cellKey);
    if (h == cells.end()) return nullptr;
    if (col) *col = &h->second.first->cols[h->second.second];
    return h->second.first;
}

const Section* Form::section(string_view id) const {
    for (auto& s : sections) if (s->id == id) return s.get();
    return nullptr;
}

string Form::labelOf(const string& cellKey) const {
    const Col* c = nullptr;
    const Row* r = find(cellKey, &c);
    if (!r) return cellKey;
    return c->label.empty() ? r->fullLabel() : r->fullLabel() + " (" + lower(c->label) + ")";
}

} // namespace aoc
