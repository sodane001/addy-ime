#pragma once
// Include before Dictionary.h in read-only replay tools. Learning being
// disabled by itself does not disable personal entries and candidate pins.
// Keep these measurements independent of the Windows account running them.
#include <windows.h>
#include <shlobj.h>
#include <string>
#include <cwchar>
#include <cstdlib>

namespace AddyTest {
struct EmptyProfile {
    std::wstring root;
    EmptyProfile() {
        wchar_t temp[MAX_PATH] = {};
        const DWORD n = GetTempPathW(MAX_PATH, temp);
        if (!n || n >= MAX_PATH) std::abort();
        root = std::wstring(temp) + L"AddyReplay-" + std::to_wstring(GetCurrentProcessId()) +
               L"-" + std::to_wstring(GetTickCount64());
        // No fallback to an existing folder, including the real profile.
        if (root.size() + 40 >= MAX_PATH || !CreateDirectoryW(root.c_str(), nullptr)) std::abort();
    }
    ~EmptyProfile() {
        RemoveDirectoryW((root + L"\\AddyIME").c_str()); // empty folders only
        RemoveDirectoryW(root.c_str());
    }
};
inline HRESULT WINAPI Folder(HWND h, int id, HANDLE token, DWORD flags, LPWSTR out) {
    if ((id & 0xff) != CSIDL_LOCAL_APPDATA) return SHGetFolderPathW(h, id, token, flags, out);
    static EmptyProfile profile;
    std::wcscpy(out, profile.root.c_str());
    return S_OK;
}
}
#define SHGetFolderPathW AddyTest::Folder
