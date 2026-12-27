#include "app.h"

#include <objbase.h>
#include <shellapi.h>
#include <shlobj.h>

using namespace aoc;

/// AOC4_DATA, then a folder named AOC4-Data beside the program, then the folder of the person.
static string dataFolder() {
    wchar_t s[4096];
    DWORD n = GetEnvironmentVariableW(L"AOC4_DATA", s, 4096);
    if (n > 0 && n < 4096) return ui::narrow(s);
    n = GetModuleFileNameW(nullptr, s, 4096);
    string beside = joinPath(folderOf(ui::narrow(s, (int)n)), "AOC4-Data");
    if (folderExists(beside)) return beside;
    PWSTR p = nullptr;
    SHGetKnownFolderPath(FOLDERID_LocalAppData, 0, nullptr, &p);
    string local = p ? ui::narrow(p) : ".";
    CoTaskMemFree(p);
    return joinPath(local, "AOC4-Filler");
}

int WINAPI wWinMain(HINSTANCE, HINSTANCE, PWSTR, int) {
    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
    ui::startDrawing();
    int result = 0;
    try {
        string folder = dataFolder();
        vector<string> files;
        int count = 0;
        if (LPWSTR* args = CommandLineToArgvW(GetCommandLineW(), &count)) {
            for (int i = 1; i < count; i++) { wchar_t full[4096]; DWORD n = GetFullPathNameW(args[i], 4096, full, nullptr); if (n && n < 4096) files.push_back(ui::narrow(full)); }
            LocalFree(args);
        }
        // Two windows on the same data would overwrite each other's work, so the first one comes to the front.
        unsigned id = 5381;
        for (char c : lower(folder)) id = id * 33 + (unsigned char)c;
        CreateMutexW(nullptr, FALSE, (L"AOC4-Filler-" + std::to_wstring(id)).c_str());
        if (GetLastError() == ERROR_ALREADY_EXISTS) if (HWND other = FindWindowW(L"Aoc4Surface", L"AOC-4 Filler")) {
            string text;
            for (const string& f : files) text += f + "\n";
            COPYDATASTRUCT d = { 0xA0C4, (DWORD)text.size(), text.empty() ? nullptr : &text[0] };
            DWORD process = 0;
            GetWindowThreadProcessId(other, &process);
            AllowSetForegroundWindow(process);
            SendMessageW(other, WM_COPYDATA, 0, (LPARAM)&d);
            return 0;
        }
        ui::App app(folder);
        if (!app.start()) return 1;
        if (!files.empty()) app.takeFiles(files);
        MSG m;
        while (GetMessageW(&m, nullptr, 0, 0) > 0) { TranslateMessage(&m); DispatchMessageW(&m); }
        result = (int)m.wParam;
    } catch (const std::exception& e) {
        MessageBoxW(nullptr, ui::wide(string("The program could not start. ") + e.what()).c_str(), L"AOC-4 Filler", MB_ICONERROR);
        result = 1;
    }
    ui::stopDrawing();
    return result;
}
