#pragma once
#include "canvas.h"
#include "../read/extract.h"

namespace aoc::ui {

/// Asks for files to open. filter is "Name|*.a;*.b".
vector<string> askOpen(HWND owner, const string& title, const string& filter, bool many);
/// Asks for a name to save under. Empty when the person cancels.
string askSave(HWND owner, const string& title, const string& name, const string& filter);
bool confirm(HWND owner, const string& question, const string& detail);
/// Opens a file or a folder with the program that Windows uses for it.
void openWith(const string& path);
void showInFolder(const string& path);

string clipboardText();
void copyText(HWND owner, const string& text);
/// What was copied: files, a table from Excel, or text.
struct Clip { vector<string> files; string html, text; };
Clip clipboard();

/// Files of the last days in the folders where accounts usually land, newest first.
struct Recent { string path; int64_t time; };
vector<Recent> recentFiles(int days, size_t most);

/// Asks a TallyPrime that is open on this computer. Nothing when it does not answer.
optional<string> askTally(const string& xml, int milliseconds);
/// Name of the company that is open in it
optional<string> openCompany();

/// Types text into whatever field has the cursor, as if from the keyboard.
void typeKeys(const string& text, bool tab);

} // namespace aoc::ui
