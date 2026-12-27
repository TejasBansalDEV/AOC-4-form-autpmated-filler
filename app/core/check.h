#pragma once
#include "filing.h"

namespace aoc {

struct Issue {
    bool error = false;
    string key, text;
    const Section* section() const { const Row* r = Form::get().find(key); return r ? r->section : nullptr; }
};

namespace check {
/// Everything that MCA would refuse (errors) or that deserves a look, errors first.
vector<Issue> run(const Filing& f);
bool anyError(const vector<Issue>& issues);
/// Last day to file without a late fee, from the fee rules in MCA's instruction kit.
optional<Date> dueDate(const Filing& f, string& why);
/// Linked forms and attachments that this filing needs besides the figures.
vector<string> alsoNeeded(const Filing& f);
bool validCin(const string& s);
bool validPan(const string& s);
bool validDin(const string& s);
}

} // namespace aoc
