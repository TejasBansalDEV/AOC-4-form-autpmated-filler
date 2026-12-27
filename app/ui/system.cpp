#include "system.h"
#include "../core/xml.h"

#include <winsock2.h>
#include <ws2tcpip.h>

#include <algorithm>
#include <commdlg.h>
#include <cderr.h>
#include <shellapi.h>
#include <shlobj.h>

namespace aoc::ui {

static std::wstring filterOf(const string& filter) {
    std::wstring f;
    for (const string& part : split(filter, '|')) { f += wide(part); f += L'\0'; }
    f += L"All files"; f += L'\0'; f += L"*.*"; f += L'\0';
    return f;
}

vector<string> askOpen(HWND owner, const string& title, const string& filter, bool many) {
    vector<wchar_t> buffer(65536);
    std::wstring f = filterOf(filter), t = wide(title);
    OPENFILENAMEW o{};
    o.lStructSize = sizeof o;
    o.hwndOwner = owner;
    o.lpstrFilter = f.c_str();
    o.lpstrFile = buffer.data();
    o.nMaxFile = (DWORD)buffer.size();
    o.lpstrTitle = t.c_str();
    o.Flags = OFN_EXPLORER | OFN_FILEMUSTEXIST | OFN_HIDEREADONLY | OFN_NOCHANGEDIR | (many ? OFN_ALLOWMULTISELECT : 0);
    if (!GetOpenFileNameW(&o)) { if (CommDlgExtendedError() == FNERR_BUFFERTOOSMALL) throw Fail("Too many files at once. Choose fewer files."); return {}; }
    vector<string> files;
    const wchar_t* p = buffer.data();
    string first = narrow(p);
    p += wcslen(p) + 1;
    if (!*p) return { first };
    for (; *p; p += wcslen(p) + 1) files.push_back(joinPath(first, narrow(p)));
    return files;
}

string askSave(HWND owner, const string& title, const string& name, const string& filter) {
    vector<wchar_t> buffer(4096);
    std::wstring n = wide(name), f = filterOf(filter), t = wide(title), e = wide(extension(name).substr(extension(name).empty() ? 0 : 1));
    std::copy_n(n.c_str(), std::min(n.size(), buffer.size() - 1), buffer.data());
    OPENFILENAMEW o{};
    o.lStructSize = sizeof o;
    o.hwndOwner = owner;
    o.lpstrFilter = f.c_str();
    o.lpstrFile = buffer.data();
    o.nMaxFile = (DWORD)buffer.size();
    o.lpstrTitle = t.c_str();
    o.lpstrDefExt = e.c_str();
    o.Flags = OFN_EXPLORER | OFN_OVERWRITEPROMPT | OFN_HIDEREADONLY | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR;
    return GetSaveFileNameW(&o) ? narrow(buffer.data()) : "";
}

bool confirm(HWND owner, const string& question, const string& detail) { return MessageBoxW(owner, wide(question + "\n\n" + detail).c_str(), L"AOC-4 Filler", MB_OKCANCEL | MB_ICONQUESTION | MB_DEFBUTTON2) == IDOK; }

void openWith(const string& path) {
    if ((INT_PTR)ShellExecuteW(nullptr, L"open", wide(path).c_str(), nullptr, nullptr, SW_SHOWNORMAL) <= 32) throw Fail("Windows has no program to open " + baseName(path) + ".");
}

void showInFolder(const string& path) { ShellExecuteW(nullptr, nullptr, L"explorer.exe", wide("/select,\"" + path + "\"").c_str(), nullptr, SW_SHOWNORMAL); }

// ---- Clipboard

static string dataOf(UINT format) {
    string r;
    if (HANDLE h = GetClipboardData(format)) if (void* p = GlobalLock(h)) { r.assign((const char*)p, GlobalSize(h)); GlobalUnlock(h); }
    return r;
}

static bool openClipboard(HWND owner) { for (int i = 0; i < 10; i++) { if (OpenClipboard(owner)) return true; Sleep(30); } return false; }

static string textNow() { string raw = dataOf(CF_UNICODETEXT); return narrow(std::wstring((const wchar_t*)raw.data(), raw.size() / 2).c_str()); }

string clipboardText() {
    if (!openClipboard(nullptr)) return "";
    string t = textNow();
    CloseClipboard();
    return t;
}

void copyText(HWND owner, const string& text) {
    if (!openClipboard(owner)) throw Fail("Another program is using the clipboard. Try again.");
    EmptyClipboard();
    std::wstring w = wide(text);
    HGLOBAL h = GlobalAlloc(GMEM_MOVEABLE, (w.size() + 1) * 2);
    if (h) { memcpy(GlobalLock(h), w.c_str(), (w.size() + 1) * 2); GlobalUnlock(h); if (!SetClipboardData(CF_UNICODETEXT, h)) GlobalFree(h); }
    CloseClipboard();
}

Clip clipboard() {
    Clip c;
    if (!openClipboard(nullptr)) throw Fail("Another program is using the clipboard. Try again.");
    if (HDROP drop = (HDROP)GetClipboardData(CF_HDROP)) {
        for (UINT i = 0, n = DragQueryFileW(drop, 0xFFFFFFFF, nullptr, 0); i < n; i++) { std::wstring p(DragQueryFileW(drop, i, nullptr, 0) + 1, 0); DragQueryFileW(drop, i, &p[0], (UINT)p.size()); c.files.push_back(narrow(p.c_str())); }
    }
    c.html = dataOf(RegisterClipboardFormatW(L"HTML Format")).c_str();
    size_t start = c.html.find("StartHTML:"), body = c.html.find('<');
    if (start != string::npos && body != string::npos) c.html.erase(0, body);
    c.text = textNow();
    CloseClipboard();
    return c;
}

// ---- Files

static string knownFolder(const KNOWNFOLDERID& id) {
    PWSTR p = nullptr;
    string r;
    if (SHGetKnownFolderPath(id, 0, nullptr, &p) == S_OK) r = narrow(p);
    CoTaskMemFree(p);
    return r;
}

vector<Recent> recentFiles(int days, size_t most) {
    vector<string> folders;
    for (const KNOWNFOLDERID* id : { &FOLDERID_Downloads, &FOLDERID_Desktop, &FOLDERID_Documents }) folders.push_back(knownFolder(*id));
    // TallyPrime saves its exports in its own folder unless told otherwise.
    wchar_t drives[256];
    DWORD n = GetLogicalDriveStringsW(255, drives);
    drives[std::min<DWORD>(n, 255)] = 0;
    for (const wchar_t* d = drives; *d; d += wcslen(d) + 1) {
        if (GetDriveTypeW(d) != DRIVE_FIXED) continue;
        for (const wchar_t* place : { L"Program Files\\Tally*", L"Program Files (x86)\\Tally*", L"Tally*", L"Program Files\\TallyPrime\\Export*" }) {
            WIN32_FIND_DATAW f;
            std::wstring pattern = std::wstring(d) + place;
            HANDLE h = FindFirstFileW(pattern.c_str(), &f);
            if (h == INVALID_HANDLE_VALUE) continue;
            do if (f.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) folders.push_back(folderOf(narrow(pattern.c_str())) + "\\" + narrow(f.cFileName)); while (FindNextFileW(h, &f));
            FindClose(h);
        }
    }
    vector<Recent> list;
    int64_t since = nowMillis() / 1000 - days * 86400LL;
    std::set<string> seen;
    for (const string& folder : folders) {
        if (folder.empty() || !seen.insert(lower(folder)).second) continue;
        WIN32_FIND_DATAW f;
        HANDLE h = FindFirstFileW(wide(folder + "\\*").c_str(), &f);
        if (h == INVALID_HANDLE_VALUE) continue;
        do {
            if (f.dwFileAttributes & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_HIDDEN)) continue;
            string name = narrow(f.cFileName);
            if (!canImport(name) || starts(name, "~$") || starts(name, "AOC-4 ")) continue;
            int64_t time = (int64_t)(((uint64_t)f.ftLastWriteTime.dwHighDateTime << 32 | f.ftLastWriteTime.dwLowDateTime) / 10000000ULL) - 11644473600LL;
            if (time >= since) list.push_back({ joinPath(folder, name), time });
        } while (FindNextFileW(h, &f));
        FindClose(h);
    }
    std::sort(list.begin(), list.end(), [](const Recent& a, const Recent& b) { return a.time > b.time; });
    if (list.size() > most) list.resize(most);
    return list;
}

// ---- Tally

optional<string> askTally(const string& xml, int milliseconds) {
    static bool started = [] { WSADATA d; return WSAStartup(MAKEWORD(2, 2), &d) == 0; }();
    if (!started) return {};
    SOCKET s = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (s == INVALID_SOCKET) return {};
    struct Close { SOCKET s; ~Close() { closesocket(s); } } close{ s };
    u_long on = 1, off = 0;
    ioctlsocket(s, FIONBIO, &on);
    sockaddr_in to{};
    to.sin_family = AF_INET;
    to.sin_port = htons(9000);
    to.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    connect(s, (sockaddr*)&to, sizeof to);
    fd_set ready;
    FD_ZERO(&ready);
    FD_SET(s, &ready);
    timeval wait = { 0, 400000 };
    if (select(0, nullptr, &ready, nullptr, &wait) != 1) return {};
    ioctlsocket(s, FIONBIO, &off);
    DWORD limit = (DWORD)milliseconds;
    setsockopt(s, SOL_SOCKET, SO_RCVTIMEO, (const char*)&limit, sizeof limit);
    setsockopt(s, SOL_SOCKET, SO_SNDTIMEO, (const char*)&limit, sizeof limit);
    string ask = "POST / HTTP/1.0\r\nHost: localhost:9000\r\nContent-Type: text/xml; charset=utf-8\r\nContent-Length: " + std::to_string(xml.size()) + "\r\nConnection: close\r\n\r\n" + xml;
    for (size_t at = 0; at < ask.size();) { int n = send(s, ask.data() + at, (int)(ask.size() - at), 0); if (n <= 0) return {}; at += (size_t)n; }
    string answer;
    char buffer[16384];
    size_t length = string::npos, body = string::npos;
    while (answer.size() < 200u << 20) {
        int n = recv(s, buffer, sizeof buffer, 0);
        if (n <= 0) break;
        answer.append(buffer, (size_t)n);
        if (body == string::npos && (body = answer.find("\r\n\r\n")) != string::npos) {
            body += 4;
            string head = lower(answer.substr(0, body));
            size_t c = head.find("content-length:");
            if (c != string::npos) length = (size_t)atoll(head.c_str() + c + 15);
        }
        if (body != string::npos && length != string::npos && answer.size() >= body + length) break;
    }
    if (body == string::npos || !starts(answer, "HTTP/")) return {};
    return answer.substr(body);
}

optional<string> openCompany() {
    auto a = askTally("<ENVELOPE><HEADER><VERSION>1</VERSION><TALLYREQUEST>Export</TALLYREQUEST><TYPE>Function</TYPE><ID>$$CurrentCompany</ID></HEADER><BODY><DESC/></BODY></ENVELOPE>", 3000);
    if (!a || !has(*a, "<ENVELOPE>")) return {};
    size_t from = a->find("<RESULT"), open = from == string::npos ? from : a->find('>', from), end = open == string::npos ? open : a->find("</RESULT>", open);
    if (end == string::npos) return string();
    return trim(replaceAll(a->substr(open + 1, end - open - 1), "&amp;", "&"));
}

// ---- Keys

void typeKeys(const string& text, bool tab) {
    vector<INPUT> list;
    auto key = [&](WORD vk, WORD scan, DWORD flags) { INPUT i{}; i.type = INPUT_KEYBOARD; i.ki.wVk = vk; i.ki.wScan = scan; i.ki.dwFlags = flags; list.push_back(i); };
    for (wchar_t c : wide(text)) {
        if (c == L'\r') continue;
        if (c == L'\n') c = L' ';
        key(0, c, KEYEVENTF_UNICODE);
        key(0, c, KEYEVENTF_UNICODE | KEYEVENTF_KEYUP);
    }
    if (tab) { key(VK_TAB, 0, 0); key(VK_TAB, 0, KEYEVENTF_KEYUP); }
    if (SendInput((UINT)list.size(), list.data(), sizeof(INPUT)) != list.size()) throw Fail("Windows did not let the value be typed. Use Copy instead.");
}

} // namespace aoc::ui
