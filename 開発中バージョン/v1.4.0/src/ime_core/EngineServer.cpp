#include <windows.h>
#include <sddl.h>
#include <objbase.h>
#include <mutex>
#include <thread>
#include <list>
#include <memory>
#include <unordered_map>
#include <string>
#include <vector>

#include "Settings.h"
#include "Addy/Conversion.h"
#include "EngineProtocol.h"

namespace {

static constexpr size_t kLruCacheCapacity = 4096;

// A clause refresh contains the preceding text but not the following
// clauses. Retain the exact segment hints that were delivered on this
// pipe, even when the batch reply came from the cache.
struct BatchContext {
    DictionaryEngine::SentenceState state;
    uint64_t id;
};
using BatchPtr = std::shared_ptr<const BatchContext>;
struct CachedAnswer {
    std::vector<uint8_t> bytes;
    BatchPtr batch;
};

struct LruCache {
    using ListType = std::list<std::pair<std::string, CachedAnswer>>;
    ListType items;
    std::unordered_map<std::string, ListType::iterator> index;
    uint64_t generation = 0;

    bool Get(const std::string& key, std::vector<uint8_t>& out, BatchPtr& batch) {
        auto it = index.find(key);
        if (it == index.end()) return false;
        items.splice(items.begin(), items, it->second);
        out = it->second->second.bytes;
        batch = it->second->second.batch;
        return true;
    }

    void Put(std::string key, const std::vector<uint8_t>& val, BatchPtr batch) {
        auto it = index.find(key);
        if (it != index.end()) {
            it->second->second = {val, std::move(batch)};
            items.splice(items.begin(), items, it->second);
            return;
        }
        if (items.size() >= kLruCacheCapacity) {
            auto last = items.end();
            --last;
            index.erase(last->first);
            items.pop_back();
        }
        items.emplace_front(std::move(key), CachedAnswer{val, std::move(batch)});
        index[items.front().first] = items.begin();
    }

    void Clear() {
        ++generation;
        index.clear();
        items.clear();
    }
};

std::mutex g_engineMutex;
Addy::Engine g_dict;
LruCache g_cache;
uint64_t g_lastBatchId = 0; // under g_engineMutex
struct PipeContext {
    BatchPtr batch;
    ULONGLONG tick = 0;
    uint64_t generation = 0;
    void Set(BatchPtr snapshot) {
        batch = std::move(snapshot);
        tick = GetTickCount64();
        generation = g_cache.generation;
    }
};
std::once_flag g_warmed;
void WarmUp() {
    std::call_once(g_warmed, [] { g_dict.EnsureLoaded(GetModuleHandleW(nullptr)); });
}

// Under g_engineMutex. Check the versions that the dictionary actually
// loaded, including removals from the settings window or another process.
void RefreshCache() {
    static DictionaryEngine::ProfileVersions last{};
    const auto now = g_dict.RefreshPersonalFiles();
    if (last != now) {
        last = now;
        g_cache.Clear();
    }
}

void HandleRequest(const std::vector<uint8_t>& req, std::vector<uint8_t>& resp, PipeContext& client) {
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

    WarmUp();
    std::lock_guard<std::mutex> lock(g_engineMutex);
    RefreshCache();

    const bool segment = op == AddyIpc::OP_SEGMENT_CLAUSES || op == AddyIpc::OP_SEGMENT_AND_CONVERT;
    if (segment || client.generation != g_cache.generation || GetTickCount64() - client.tick >= 120000)
        client.batch.reset();
    BatchPtr snapshot;
    std::string cacheKey;
    if (cacheable) {
        cacheKey.assign(reinterpret_cast<const char*>(req.data()), req.size());
        if (op == AddyIpc::OP_CONVERT) {
            const uint64_t id = client.batch ? client.batch->id : 0;
            cacheKey.append(reinterpret_cast<const char*>(&id), sizeof(id));
        }
        if (g_cache.Get(cacheKey, resp, snapshot)) {
            if (segment) client.Set(std::move(snapshot));
            return;
        }
    }

    bool skipStoreCache = false;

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
            uint8_t enableLearn = 1; // v1.2.10
            if (r.pos < r.size) r.ReadU8(enableLearn);
            std::wstring outCanon, outExact;
            bool res = g_dict.TryMixedSentenceConvert(rawAscii, allowMsIme != 0, outCanon, outExact, enableLearn != 0);
            w.WriteU8(res ? 1 : 0);
            w.WriteWStr(outCanon);
            w.WriteWStr(outExact);
            break;
        }
        case AddyIpc::OP_SEGMENT_CLAUSES: {
            std::wstring reading;
            uint8_t allowMsIme = 0;
            if (!r.ReadWStr(reading) || !r.ReadU8(allowMsIme)) return;
            g_dict.ClearLeft();
            auto segs = g_dict.SegmentIntoClauses(reading, allowMsIme != 0);
            w.WriteU32((uint32_t)segs.size());
            for (const auto& s : segs) w.WriteWStr(s);
            break;
        }
        case AddyIpc::OP_CONVERT: {
            std::wstring reading, rawAscii, prevContext;
            uint8_t useMsIme = 0, autoEn = 0, autoTypo = 0, enableLearn = 0;
            uint8_t enablePred = 1, enableDyn = 1;
            int32_t maxCands = 9;
            if (!r.ReadWStr(reading) || !r.ReadWStr(rawAscii) ||
                !r.ReadU8(useMsIme) || !r.ReadU8(autoEn) ||
                !r.ReadI32(maxCands) || !r.ReadU8(autoTypo) || !r.ReadU8(enableLearn)) {
                return;
            }
            std::wstring before; // v1.2.10: the whole text up to this clause (prevContext: the clause before it)
            std::wstring beforeReading; // v1.2.11
            if (r.pos < r.size) {
                r.ReadU8(enablePred);
                r.ReadU8(enableDyn);
                r.ReadWStr(prevContext);
                if (r.pos < r.size) r.ReadWStr(before);
                if (r.pos < r.size) r.ReadWStr(beforeReading);
            }
            if (enableDyn && DictionaryEngine::IsDynamicTimeKeyword(reading)) {
                skipStoreCache = true;
            }
            DictionaryEngine::SentenceState context;
            // A one-clause live preview repeats the conversion with the
            // original keystrokes and the user's automatic English setting.
            const bool liveSolo = client.batch && client.batch->state.list.size() == 1 &&
                                  client.batch->state.list.front() == reading;
            if (client.batch && (liveSolo || (!autoEn && rawAscii == reading))) {
                context = client.batch->state;
                context.tick = client.tick;
            }
            g_dict.PutSentence1210(context);
            auto cands = g_dict.ConvertClause(reading, rawAscii, useMsIme != 0, autoEn != 0,
                                              maxCands, autoTypo != 0, enableLearn != 0,
                                              enablePred != 0, enableDyn != 0, prevContext, before, beforeReading);
            w.WriteCandidates(cands);
            break;
        }
        case AddyIpc::OP_SEGMENT_AND_CONVERT: {
            std::wstring reading, prevContext, before, beforeReading;
            uint8_t allowMsIme = 0, autoTypo = 0, enableLearn = 0;
            uint8_t enablePred = 1, enableDyn = 1;
            int32_t maxCands = 9;
            if (!r.ReadWStr(reading) || !r.ReadU8(allowMsIme) ||
                !r.ReadI32(maxCands) || !r.ReadU8(autoTypo) || !r.ReadU8(enableLearn)) {
                return;
            }
            if (r.pos < r.size) {
                r.ReadU8(enablePred);
                r.ReadU8(enableDyn);
                r.ReadWStr(prevContext);
            }
            // v1.2.10: the text committed just before helps to choose (clause-by-clause typing). v1.2.11: all of the sentence, with its reading
            const bool pieces = r.pos < r.size && r.ReadWStr(before) && r.pos < r.size && r.ReadWStr(beforeReading);
            const auto batch = Addy::ConvertSentence(g_dict, reading,
                {allowMsIme != 0, maxCands, autoTypo != 0, enableLearn != 0, enablePred != 0, enableDyn != 0},
                {prevContext, pieces ? before : prevContext, pieces ? beforeReading : std::wstring()});
            w.WriteU32((uint32_t)batch.size());
            for (const auto& [kana, candidates] : batch) {
                if (enableDyn && Addy::Engine::IsDynamicTimeKeyword(kana)) skipStoreCache = true;
                w.WriteWStr(kana);
                w.WriteCandidates(candidates);
            }
            break;
        }
        case AddyIpc::OP_RECORD_LEARNING: {
            std::wstring reading, surface, prevContext, instead;
            if (!r.ReadWStr(reading) || !r.ReadWStr(surface)) return;
            if (r.pos < r.size) r.ReadWStr(prevContext);
            if (r.pos < r.size) r.ReadWStr(instead); // v1.2.10: what was shown first, when the user took another candidate
            const bool stored = g_dict.RecordLearning(reading, surface, prevContext, instead);
            if (stored) g_cache.Clear();
            w.WriteU8(stored ? 1 : 0);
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
            g_cache.Clear();
            w.WriteU8(1);
            break;
        }
        case AddyIpc::OP_UNLEARN_ENTRY: {
            std::wstring reading, surface, prevContext;
            if (!r.ReadWStr(reading) || !r.ReadWStr(surface)) return;
            if (r.pos < r.size) r.ReadWStr(prevContext);
            g_dict.UnlearnEntry(reading, surface, prevContext);
            g_cache.Clear();
            w.WriteU8(1);
            break;
        }
        default:
            return;
    }

    resp = std::move(w.buf);
    if (segment && !resp.empty()) {
        snapshot = std::make_shared<BatchContext>(BatchContext{g_dict.TakeSentence1210(), ++g_lastBatchId});
        client.Set(snapshot);
    }
    if (cacheable && !skipStoreCache && !resp.empty()) {
        g_cache.Put(std::move(cacheKey), resp, std::move(snapshot));
    }
}

// v1.2.10: the answer when a request throws: the text as typed. (No answer, or an empty one, would send the text service to its own
// copy of the engine inside the user's program, where the same text throws again.)
void AnswerAsTyped(const std::vector<uint8_t>& req, std::vector<uint8_t>& resp) {
    {
        std::lock_guard<std::mutex> lock(g_engineMutex);
        g_dict.ClearLeft();
    }
    resp.clear();
    if (req.empty()) return;
    AddyIpc::BinReader r(req.data() + 1, req.size() - 1);
    AddyIpc::BinWriter w;
    std::wstring typed;
    const auto candidate = [&] {
        CandidateItem c;
        c.text = typed;
        w.WriteCandidates({ c });
    };
    switch (req[0]) {
        case AddyIpc::OP_TRY_MIXED: w.WriteU8(0); w.WriteWStr(L""); w.WriteWStr(L""); break;
        case AddyIpc::OP_SEGMENT_CLAUSES: if (!r.ReadWStr(typed)) return; w.WriteU32(1); w.WriteWStr(typed); break;
        case AddyIpc::OP_CONVERT: if (!r.ReadWStr(typed)) return; candidate(); break;
        case AddyIpc::OP_SEGMENT_AND_CONVERT: if (!r.ReadWStr(typed)) return; w.WriteU32(1); w.WriteWStr(typed); candidate(); break;
        default: w.WriteU8(0); break;
    }
    resp = std::move(w.buf);
}

void ClientThread(HANDLE hPipe) {
    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    PipeContext client;
    std::vector<uint8_t> req;
    std::vector<uint8_t> resp;
    req.reserve(4096);
    resp.reserve(8192);

    while (AddyIpc::RecvFrame(hPipe, req)) {
        try {
            HandleRequest(req, resp, client);
        } catch (...) {
            client.batch.reset();
            AnswerAsTyped(req, resp);
        }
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

    // Let applications open the pipe while the dictionaries are being
    // checked. A cold CRC scan must not trigger a second load in each DLL.
    std::thread([] {
        CoInitializeEx(nullptr, COINIT_MULTITHREADED);
        try { WarmUp(); } catch (...) { /* next conversion retries */ }
        CoUninitialize();
    }).detach();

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
