#include <windows.h>
#include <sddl.h>
#include <objbase.h>
#include <mutex>
#include <thread>
#include <unordered_map>
#include <string>
#include <vector>

#include "Settings.h"
#include "Dictionary.h"
#include "EngineProtocol.h"

namespace {

std::mutex g_engineMutex;
DictionaryEngine g_dict;
std::unordered_map<std::string, std::vector<uint8_t>> g_cache;
FILETIME g_lastUserDictWrite = {};
ULONGLONG g_lastUserDictCheck = 0;

void InvalidateCacheIfUserDictChanged() {
    ULONGLONG now = GetTickCount64();
    if (g_lastUserDictCheck != 0 && (now - g_lastUserDictCheck) < 1000) return;
    g_lastUserDictCheck = now;

    WIN32_FILE_ATTRIBUTE_DATA fad = {};
    if (GetFileAttributesExW(SettingsManager::GetUserDictPath().c_str(), GetFileExInfoStandard, &fad)) {
        if (fad.ftLastWriteTime.dwLowDateTime != g_lastUserDictWrite.dwLowDateTime ||
            fad.ftLastWriteTime.dwHighDateTime != g_lastUserDictWrite.dwHighDateTime) {
            g_lastUserDictWrite = fad.ftLastWriteTime;
            g_cache.clear();
        }
    }
}

void HandleRequest(const std::vector<uint8_t>& req, std::vector<uint8_t>& resp) {
    resp.clear();
    if (req.empty()) return;

    uint8_t op = req[0];
    AddyIpc::BinReader r(req.data() + 1, req.size() - 1);
    AddyIpc::BinWriter w;

    if (op == AddyIpc::OP_PING) {
        w.WriteU8(1);
        w.WriteWStr(AddyIpc::ENGINE_VERSION);
        resp = std::move(w.buf);
        return;
    }

    bool cacheable = (op == AddyIpc::OP_IS_LIKELY_ENGLISH ||
                      op == AddyIpc::OP_HAS_USER_WORD ||
                      op == AddyIpc::OP_TRY_MIXED ||
                      op == AddyIpc::OP_SEGMENT_CLAUSES ||
                      op == AddyIpc::OP_CONVERT ||
                      op == AddyIpc::OP_SEGMENT_AND_CONVERT);

    std::lock_guard<std::mutex> lock(g_engineMutex);
    InvalidateCacheIfUserDictChanged();

    std::string cacheKey;
    if (cacheable) {
        cacheKey.assign(reinterpret_cast<const char*>(req.data()), req.size());
        auto it = g_cache.find(cacheKey);
        if (it != g_cache.end()) {
            resp = it->second;
            return;
        }
    }

    switch (op) {
        case AddyIpc::OP_IS_LIKELY_ENGLISH: {
            std::wstring rawAscii;
            if (!r.ReadWStr(rawAscii)) return;
            bool res = g_dict.IsLikelyEnglish(rawAscii);
            w.WriteU8(res ? 1 : 0);
            break;
        }
        case AddyIpc::OP_HAS_USER_WORD: {
            std::wstring reading, rawAscii;
            if (!r.ReadWStr(reading) || !r.ReadWStr(rawAscii)) return;
            bool res = g_dict.HasUserWord(reading, rawAscii);
            w.WriteU8(res ? 1 : 0);
            break;
        }
        case AddyIpc::OP_TRY_MIXED: {
            std::wstring rawAscii;
            uint8_t allowMsIme = 0;
            if (!r.ReadWStr(rawAscii) || !r.ReadU8(allowMsIme)) return;
            std::wstring outCanon, outExact;
            bool res = g_dict.TryMixedSentenceConvert(rawAscii, allowMsIme != 0, outCanon, outExact);
            w.WriteU8(res ? 1 : 0);
            w.WriteWStr(outCanon);
            w.WriteWStr(outExact);
            break;
        }
        case AddyIpc::OP_SEGMENT_CLAUSES: {
            std::wstring reading;
            uint8_t allowMsIme = 0;
            if (!r.ReadWStr(reading) || !r.ReadU8(allowMsIme)) return;
            auto segs = g_dict.SegmentIntoClauses(reading, allowMsIme != 0);
            w.WriteU32((uint32_t)segs.size());
            for (const auto& s : segs) w.WriteWStr(s);
            break;
        }
        case AddyIpc::OP_CONVERT: {
            std::wstring reading, rawAscii;
            uint8_t useMsIme = 0, autoEn = 0, autoTypo = 0, enableLearn = 0;
            int32_t maxCands = 9;
            if (!r.ReadWStr(reading) || !r.ReadWStr(rawAscii) ||
                !r.ReadU8(useMsIme) || !r.ReadU8(autoEn) ||
                !r.ReadI32(maxCands) || !r.ReadU8(autoTypo) || !r.ReadU8(enableLearn)) {
                return;
            }
            auto cands = g_dict.Convert(reading, rawAscii, useMsIme != 0, autoEn != 0,
                                        maxCands, autoTypo != 0, enableLearn != 0);
            w.WriteCandidates(cands);
            break;
        }
        case AddyIpc::OP_SEGMENT_AND_CONVERT: {
            std::wstring reading;
            uint8_t allowMsIme = 0, autoTypo = 0, enableLearn = 0;
            int32_t maxCands = 9;
            if (!r.ReadWStr(reading) || !r.ReadU8(allowMsIme) ||
                !r.ReadI32(maxCands) || !r.ReadU8(autoTypo) || !r.ReadU8(enableLearn)) {
                return;
            }
            auto segs = g_dict.SegmentIntoClauses(reading, allowMsIme != 0);
            w.WriteU32((uint32_t)segs.size());
            for (const auto& sr : segs) {
                w.WriteWStr(sr);
                auto cands = g_dict.Convert(sr, sr, allowMsIme != 0, false,
                                            maxCands, autoTypo != 0, enableLearn != 0);
                w.WriteCandidates(cands);
            }
            break;
        }
        case AddyIpc::OP_RECORD_LEARNING: {
            std::wstring reading, surface;
            if (!r.ReadWStr(reading) || !r.ReadWStr(surface)) return;
            g_dict.RecordLearning(reading, surface);
            g_cache.clear();
            w.WriteU8(1);
            break;
        }
        case AddyIpc::OP_LOG_HISTORY: {
            std::wstring hostProc, mode, rawKey, reading, committed, topCands, punctMode;
            if (!r.ReadWStr(hostProc) || !r.ReadWStr(mode) || !r.ReadWStr(rawKey) ||
                !r.ReadWStr(reading) || !r.ReadWStr(committed) ||
                !r.ReadWStr(topCands) || !r.ReadWStr(punctMode)) {
                return;
            }
            SettingsManager::AppendConversionHistory(
                AddyIpc::ENGINE_VERSION, mode, rawKey, reading, committed, topCands, punctMode, hostProc);
            w.WriteU8(1);
            break;
        }
        case AddyIpc::OP_ADJUST_CAND_PREF: {
            std::wstring reading, surface;
            int32_t action = 0;
            if (!r.ReadWStr(reading) || !r.ReadWStr(surface) || !r.ReadI32(action)) return;
            g_dict.AdjustCandidatePref(reading, surface, action);
            g_cache.clear();
            w.WriteU8(1);
            break;
        }
        default:
            return;
    }

    resp = std::move(w.buf);
    if (cacheable && !resp.empty()) {
        if (g_cache.size() >= 2048) {
            g_cache.clear();
        }
        g_cache.emplace(std::move(cacheKey), resp);
    }
}

void ClientThread(HANDLE hPipe) {
    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    std::vector<uint8_t> req;
    std::vector<uint8_t> resp;
    req.reserve(4096);
    resp.reserve(8192);

    while (AddyIpc::RecvFrame(hPipe, req)) {
        HandleRequest(req, resp);
        if (!AddyIpc::SendFrame(hPipe, resp)) {
            break;
        }
    }

    FlushFileBuffers(hPipe);
    DisconnectNamedPipe(hPipe);
    CloseHandle(hPipe);
    CoUninitialize();
}

} // namespace

int WINAPI wWinMain(HINSTANCE hInstance, HINSTANCE, PWSTR, int) {
    HANDLE hMutex = CreateMutexW(nullptr, TRUE, AddyIpc::MUTEX_NAME);
    if (!hMutex || GetLastError() == ERROR_ALREADY_EXISTS) {
        if (hMutex) CloseHandle(hMutex);
        return 0;
    }

    CoInitializeEx(nullptr, COINIT_MULTITHREADED);

    // Pre-warm the 7.91M-word mmap dictionary once for all apps
    {
        std::lock_guard<std::mutex> lock(g_engineMutex);
        g_dict.EnsureLoaded(hInstance);
    }

    // Trigger silent once-per-day startup update check in background (respects user toggle & 24h throttle!)
    std::thread([hInstance]() {
        Sleep(4000);
        std::wstring appExe = SettingsManager::GetAppExePath(hInstance);
        if (!appExe.empty() && GetFileAttributesW(appExe.c_str()) != INVALID_FILE_ATTRIBUTES) {
            std::wstring cmd = L"\"" + appExe + L"\" --check-update";
            STARTUPINFOW si = {};
            si.cb = sizeof(si);
            si.dwFlags = STARTF_USESHOWWINDOW;
            si.wShowWindow = SW_HIDE;
            PROCESS_INFORMATION pi = {};
            if (CreateProcessW(appExe.c_str(), &cmd[0], nullptr, nullptr, FALSE,
                               CREATE_NO_WINDOW | DETACHED_PROCESS, nullptr, nullptr, &si, &pi)) {
                CloseHandle(pi.hThread);
                CloseHandle(pi.hProcess);
            }
        }
    }).detach();

    // Build AppContainer / Low-Integrity friendly security descriptor
    // so Chrome Sandbox, Electron, UWP, Edge, IDE, and normal Win32 apps can all connect!
    SECURITY_ATTRIBUTES sa = {};
    sa.nLength = sizeof(sa);
    sa.bInheritHandle = FALSE;
    PSECURITY_DESCRIPTOR pSd = nullptr;
    if (ConvertStringSecurityDescriptorToSecurityDescriptorW(
            L"S:(ML;;NW;;;LW)D:(A;;GRGW;;;WD)(A;;GRGW;;;AC)",
            SDDL_REVISION_1, &pSd, nullptr)) {
        sa.lpSecurityDescriptor = pSd;
    }

    while (true) {
        HANDLE hPipe = CreateNamedPipeW(
            AddyIpc::PIPE_NAME,
            PIPE_ACCESS_DUPLEX,
            PIPE_TYPE_BYTE | PIPE_READMODE_BYTE | PIPE_WAIT,
            PIPE_UNLIMITED_INSTANCES,
            65536,
            65536,
            0,
            pSd ? &sa : nullptr);

        if (hPipe == INVALID_HANDLE_VALUE) {
            Sleep(50);
            continue;
        }

        BOOL connected = ConnectNamedPipe(hPipe, nullptr)
            ? TRUE
            : (GetLastError() == ERROR_PIPE_CONNECTED);

        if (connected) {
            std::thread(ClientThread, hPipe).detach();
        } else {
            CloseHandle(hPipe);
        }
    }

    if (pSd) LocalFree(pSd);
    CoUninitialize();
    CloseHandle(hMutex);
    return 0;
}
