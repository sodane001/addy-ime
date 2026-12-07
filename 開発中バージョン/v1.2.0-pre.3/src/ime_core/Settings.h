#pragma once
#include <windows.h>
#include <shlobj.h>
#include <string>
#include <fstream>
#include <sstream>
#include <algorithm>

struct ShortcutConfig {
    bool ctrl = true;
    bool shift = true;
    bool alt = false;
    UINT vk = 'A';
    std::wstring display = L"Ctrl+Shift+A";

    bool Matches(WPARAM wParam) const {
        if ((UINT)wParam != vk) return false;
        bool isCtrl = (GetKeyState(VK_CONTROL) & 0x8000) != 0;
        bool isShift = (GetKeyState(VK_SHIFT) & 0x8000) != 0;
        bool isAlt = (GetKeyState(VK_MENU) & 0x8000) != 0;
        return (isCtrl == ctrl) && (isShift == shift) && (isAlt == alt);
    }
};

struct AddySettings {
    ShortcutConfig quickAddShortcut = { true, true, false, 'A', L"Ctrl+Shift+A" };
    ShortcutConfig settingsShortcut = { true, true, false, 'S', L"Ctrl+Shift+S" };
    int maxCandidates = 9;
    bool rememberLastCommitted = true;
    bool useMsImeFallback = true;
    bool autoConvert = true;
    int autoConvertDelayMs = 450;
    bool autoEnglishMix = true;
    bool autoCorrectTypo = true;
    bool enableLearning = true;
    bool enablePrediction = true;
    bool enableDynamicConvert = true;
    bool enableUndoCommit = true;
    bool saveConversionHistory = false;
    std::wstring punctuationMode = L"jp"; // "jp" (。、), "en" (.,), "mixed" (.、)
    std::wstring themeMode = L"auto"; // "auto", "light", "dark"
};

class SettingsManager {
public:
    static std::wstring GetDataDir() {
        static std::wstring cachedDir;
        if (!cachedDir.empty()) return cachedDir;
        wchar_t path[MAX_PATH] = {};
        if (SUCCEEDED(SHGetFolderPathW(nullptr, CSIDL_LOCAL_APPDATA, nullptr, 0, path))) {
            cachedDir = std::wstring(path) + L"\\AddyIME";
            CreateDirectoryW(cachedDir.c_str(), nullptr);
            return cachedDir;
        }
        return L"";
    }

    static std::wstring GetSettingsPath() {
        return GetDataDir() + L"\\settings.json";
    }

    static std::wstring GetUserDictPath() {
        return GetDataDir() + L"\\user_dict.tsv";
    }

    static std::wstring GetLearningPath() {
        return GetDataDir() + L"\\learning.tsv";
    }

    static std::wstring GetBigramLearningPath() {
        return GetDataDir() + L"\\bigram_learning.tsv";
    }

    static std::wstring GetCandPrefsPath() {
        return GetDataDir() + L"\\cand_prefs.tsv";
    }

    static std::wstring GetHistoryPath() {
        return GetDataDir() + L"\\conversion_history.tsv";
    }

    static std::wstring GetHostProcessName() {
        static std::wstring cachedProc;
        if (!cachedProc.empty()) return cachedProc;
        wchar_t exePath[MAX_PATH] = {};
        if (GetModuleFileNameW(nullptr, exePath, MAX_PATH) > 0) {
            std::wstring p(exePath);
            size_t pos = p.find_last_of(L"\\/");
            cachedProc = (pos != std::wstring::npos) ? p.substr(pos + 1) : p;
        } else {
            cachedProc = L"unknown";
        }
        return cachedProc;
    }

    static std::wstring SanitizeTsvField(const std::wstring& s) {
        std::wstring out;
        out.reserve(s.size());
        for (wchar_t c : s) {
            if (c == L'\t' || c == L'\r' || c == L'\n') out += L' ';
            else out += c;
        }
        return out;
    }

    static void AppendConversionHistory(
        const std::wstring& version,
        const std::wstring& mode,
        const std::wstring& rawKey,
        const std::wstring& reading,
        const std::wstring& committed,
        const std::wstring& topCandidates,
        const std::wstring& punctMode,
        const std::wstring& hostProcOverride = L"") {

        std::wstring path = GetHistoryPath();
        WIN32_FILE_ATTRIBUTE_DATA fad = {};
        if (GetFileAttributesExW(path.c_str(), GetFileExInfoStandard, &fad)) {
            if (fad.nFileSizeHigh > 0 || fad.nFileSizeLow > 5 * 1024 * 1024) {
                return; // Cap log file at 5MB for safety
            }
        }

        SYSTEMTIME st = {};
        GetLocalTime(&st);
        wchar_t tsBuf[32] = {};
        wsprintfW(tsBuf, L"%04u-%02u-%02uT%02u:%02u:%02u",
            st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute, st.wSecond);

        std::wstring procName = hostProcOverride.empty() ? GetHostProcessName() : hostProcOverride;
        std::wstring lineW = std::wstring(tsBuf) + L"\t" +
            SanitizeTsvField(version) + L"\t" +
            SanitizeTsvField(procName) + L"\t" +
            SanitizeTsvField(mode) + L"\t" +
            SanitizeTsvField(rawKey) + L"\t" +
            SanitizeTsvField(reading) + L"\t" +
            SanitizeTsvField(committed) + L"\t" +
            SanitizeTsvField(topCandidates) + L"\t" +
            SanitizeTsvField(punctMode) + L"\n";

        std::string lineUtf8 = WideToUtf8(lineW);
        HANDLE hFile = CreateFileW(path.c_str(), FILE_APPEND_DATA, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (hFile != INVALID_HANDLE_VALUE) {
            DWORD written = 0;
            WriteFile(hFile, lineUtf8.c_str(), (DWORD)lineUtf8.size(), &written, nullptr);
            CloseHandle(hFile);
        }
    }

    static bool IsWindowsDarkMode() {
        HKEY hKey = nullptr;
        DWORD val = 1; // 1 = Light, 0 = Dark
        DWORD size = sizeof(val);
        if (RegOpenKeyExW(HKEY_CURRENT_USER,
            L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize",
            0, KEY_READ, &hKey) == ERROR_SUCCESS) {
            RegQueryValueExW(hKey, L"AppsUseLightTheme", nullptr, nullptr, (LPBYTE)&val, &size);
            RegCloseKey(hKey);
        }
        return (val == 0);
    }

    static bool ResolveDarkTheme(const std::wstring& themeMode) {
        if (themeMode == L"dark") return true;
        if (themeMode == L"light") return false;
        return IsWindowsDarkMode();
    }

    static std::wstring GetAppExePath(HINSTANCE hInst) {
        wchar_t dllPath[MAX_PATH] = {};
        if (GetModuleFileNameW(hInst, dllPath, MAX_PATH) > 0) {
            std::wstring p(dllPath);
            size_t pos = p.find_last_of(L"\\/");
            if (pos != std::wstring::npos) {
                std::wstring candidate = p.substr(0, pos + 1) + L"AddyIME.App.exe";
                if (GetFileAttributesW(candidate.c_str()) != INVALID_FILE_ATTRIBUTES) {
                    return candidate;
                }
            }
        }
        wchar_t pf[MAX_PATH] = {};
        if (SUCCEEDED(SHGetFolderPathW(nullptr, CSIDL_PROGRAM_FILES, nullptr, 0, pf))) {
            std::wstring candidate = std::wstring(pf) + L"\\Addy IME\\AddyIME.App.exe";
            if (GetFileAttributesW(candidate.c_str()) != INVALID_FILE_ATTRIBUTES) {
                return candidate;
            }
        }
        return L"AddyIME.App.exe";
    }

    static std::wstring Utf8ToWide(const std::string& utf8) {
        if (utf8.empty()) return L"";
        int len = MultiByteToWideChar(CP_UTF8, 0, utf8.c_str(), (int)utf8.size(), nullptr, 0);
        if (len <= 0) return L"";
        std::wstring out(len, 0);
        MultiByteToWideChar(CP_UTF8, 0, utf8.c_str(), (int)utf8.size(), &out[0], len);
        return out;
    }

    static std::string WideToUtf8(const std::wstring& wide) {
        if (wide.empty()) return "";
        int len = WideCharToMultiByte(CP_UTF8, 0, wide.c_str(), (int)wide.size(), nullptr, 0, nullptr, nullptr);
        if (len <= 0) return "";
        std::string out(len, 0);
        WideCharToMultiByte(CP_UTF8, 0, wide.c_str(), (int)wide.size(), &out[0], len, nullptr, nullptr);
        return out;
    }

    const AddySettings& Get() {
        ReloadIfChanged();
        return _settings;
    }

    void ReloadIfChanged() {
        ULONGLONG nowTick = GetTickCount64();
        if (_lastCheckTick != 0 && (nowTick - _lastCheckTick) < 1000) return;
        _lastCheckTick = nowTick;

        std::wstring path = GetSettingsPath();
        WIN32_FILE_ATTRIBUTE_DATA fad = {};
        if (!GetFileAttributesExW(path.c_str(), GetFileExInfoStandard, &fad)) {
            return;
        }
        if (fad.ftLastWriteTime.dwLowDateTime == _lastWrite.dwLowDateTime &&
            fad.ftLastWriteTime.dwHighDateTime == _lastWrite.dwHighDateTime) {
            return;
        }
        _lastWrite = fad.ftLastWriteTime;

        HANDLE hFile = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (hFile == INVALID_HANDLE_VALUE) return;
        DWORD size = GetFileSize(hFile, nullptr);
        if (size == INVALID_FILE_SIZE || size > 1024 * 1024) {
            CloseHandle(hFile);
            return;
        }
        std::string content(size, '\0');
        DWORD readBytes = 0;
        ReadFile(hFile, &content[0], size, &readBytes, nullptr);
        CloseHandle(hFile);

        ParseJson(content);
    }

    static void LaunchQuickAdd(HINSTANCE hInst, const std::wstring& reading, const std::wstring& surface, const std::wstring& inputKey = L"") {
        std::wstring exe = GetAppExePath(hInst);
        std::wstring cmd = L"\"" + exe + L"\" --quick-add";
        if (!reading.empty()) {
            cmd += L" --reading \"" + EscapeArg(reading) + L"\"";
        }
        if (!surface.empty()) {
            cmd += L" --surface \"" + EscapeArg(surface) + L"\"";
        }
        if (!inputKey.empty()) {
            cmd += L" --key \"" + EscapeArg(inputKey) + L"\"";
        }
        LaunchProcess(cmd);
    }

    static void LaunchSettings(HINSTANCE hInst) {
        std::wstring exe = GetAppExePath(hInst);
        std::wstring cmd = L"\"" + exe + L"\" --settings";
        LaunchProcess(cmd);
    }

private:
    AddySettings _settings;
    FILETIME _lastWrite = {};
    ULONGLONG _lastCheckTick = 0;

    static std::wstring EscapeArg(const std::wstring& s) {
        std::wstring out;
        out.reserve(s.size());
        for (wchar_t c : s) {
            if (c == L'\"') out += L"\\\"";
            else if (c == L'\r' || c == L'\n') continue;
            else out += c;
        }
        return out;
    }

    static void LaunchProcess(const std::wstring& cmdLine) {
        STARTUPINFOW si = {};
        si.cb = sizeof(si);
        PROCESS_INFORMATION pi = {};
        std::wstring mutableCmd = cmdLine;
        if (CreateProcessW(nullptr, &mutableCmd[0], nullptr, nullptr, FALSE, 0, nullptr, nullptr, &si, &pi)) {
            CloseHandle(pi.hThread);
            CloseHandle(pi.hProcess);
        }
    }

    static std::string ExtractObject(const std::string& json, const std::string& key) {
        std::string needle = "\"" + key + "\"";
        size_t pos = json.find(needle);
        if (pos == std::string::npos) return "";
        size_t brace = json.find('{', pos + needle.size());
        if (brace == std::string::npos) return "";
        size_t end = json.find('}', brace);
        if (end == std::string::npos) return "";
        return json.substr(brace, end - brace + 1);
    }

    static bool ParseBool(const std::string& obj, const std::string& key, bool defVal) {
        std::string needle = "\"" + key + "\"";
        size_t pos = obj.find(needle);
        if (pos == std::string::npos) return defVal;
        size_t colon = obj.find(':', pos + needle.size());
        if (colon == std::string::npos) return defVal;
        size_t valStart = obj.find_first_not_of(" \t\r\n", colon + 1);
        if (valStart == std::string::npos) return defVal;
        if (obj.compare(valStart, 4, "true") == 0) return true;
        if (obj.compare(valStart, 5, "false") == 0) return false;
        return defVal;
    }

    static int ParseInt(const std::string& obj, const std::string& key, int defVal) {
        std::string needle = "\"" + key + "\"";
        size_t pos = obj.find(needle);
        if (pos == std::string::npos) return defVal;
        size_t colon = obj.find(':', pos + needle.size());
        if (colon == std::string::npos) return defVal;
        size_t valStart = obj.find_first_not_of(" \t\r\n", colon + 1);
        if (valStart == std::string::npos) return defVal;
        try {
            return std::stoi(obj.substr(valStart));
        } catch (...) {
            return defVal;
        }
    }

    static std::wstring ParseString(const std::string& obj, const std::string& key, const std::wstring& defVal) {
        std::string needle = "\"" + key + "\"";
        size_t pos = obj.find(needle);
        if (pos == std::string::npos) return defVal;
        size_t colon = obj.find(':', pos + needle.size());
        if (colon == std::string::npos) return defVal;
        size_t q1 = obj.find('\"', colon + 1);
        if (q1 == std::string::npos) return defVal;
        size_t q2 = obj.find('\"', q1 + 1);
        if (q2 == std::string::npos) return defVal;
        std::wstring raw = Utf8ToWide(obj.substr(q1 + 1, q2 - q1 - 1));
        std::wstring out;
        out.reserve(raw.size());
        for (size_t i = 0; i < raw.size(); ++i) {
            if (raw[i] == L'\\' && i + 5 < raw.size() && raw[i + 1] == L'u') {
                wchar_t hex[5] = { raw[i + 2], raw[i + 3], raw[i + 4], raw[i + 5], 0 };
                wchar_t* endPtr = nullptr;
                unsigned long cp = wcstoul(hex, &endPtr, 16);
                if (endPtr == hex + 4) {
                    out += (wchar_t)cp;
                    i += 5;
                    continue;
                }
            }
            out += raw[i];
        }
        return out;
    }

    void ParseShortcut(const std::string& json, const std::string& key, ShortcutConfig& cfg) {
        std::string obj = ExtractObject(json, key);
        if (obj.empty()) return;
        cfg.ctrl = ParseBool(obj, "ctrl", cfg.ctrl);
        cfg.shift = ParseBool(obj, "shift", cfg.shift);
        cfg.alt = ParseBool(obj, "alt", cfg.alt);
        cfg.vk = (UINT)ParseInt(obj, "vk", (int)cfg.vk);
        cfg.display = ParseString(obj, "display", cfg.display);
    }

    void ParseJson(const std::string& json) {
        AddySettings s;
        ParseShortcut(json, "quickAddShortcut", s.quickAddShortcut);
        ParseShortcut(json, "settingsShortcut", s.settingsShortcut);
        s.maxCandidates = std::max(3, std::min(15, ParseInt(json, "maxCandidates", 9)));
        s.rememberLastCommitted = ParseBool(json, "rememberLastCommitted", true);
        s.useMsImeFallback = ParseBool(json, "useMsImeFallback", true);
        s.autoConvert = ParseBool(json, "autoConvert", true);
        s.autoConvertDelayMs = std::max(0, std::min(1500, ParseInt(json, "autoConvertDelayMs", 450)));
        s.autoEnglishMix = ParseBool(json, "autoEnglishMix", true);
        s.autoCorrectTypo = ParseBool(json, "autoCorrectTypo", true);
        s.enableLearning = ParseBool(json, "enableLearning", true);
        s.enablePrediction = ParseBool(json, "enablePrediction", true);
        s.enableDynamicConvert = ParseBool(json, "enableDynamicConvert", true);
        s.enableUndoCommit = ParseBool(json, "enableUndoCommit", true);
        s.saveConversionHistory = ParseBool(json, "saveConversionHistory", false);
        s.punctuationMode = ParseString(json, "punctuationMode", L"jp");
        s.themeMode = ParseString(json, "themeMode", L"auto");
        _settings = s;
    }
};
