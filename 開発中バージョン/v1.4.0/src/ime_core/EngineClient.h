#pragma once
#include <windows.h>
#include <shlobj.h>
#include <algorithm>
#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "Settings.h"
#include "Addy/Conversion.h"
#include "EngineProtocol.h"

class EngineClient {
public:
    ~EngineClient() {
        ClosePipe();
    }

    void EnsureLoaded(HINSTANCE hInst) {
        _hInst = hInst;
        // Avoid opening another copy of the dictionaries in this application.
        EnsureConnected();
    }

    void ReleaseMsIme() {
        ClosePipe();
        if (_fallback) {
            _fallback->ReleaseMsIme();
            _fallback.reset();
        }
    }

    bool IsLikelyEnglish(const std::wstring& rawAscii) {
        if (rawAscii.empty()) return false;
        AddyIpc::BinWriter w;
        w.Reserve(1 + 4 + rawAscii.size() * 2);
        w.WriteU8(AddyIpc::OP_IS_LIKELY_ENGLISH);
        w.WriteWStr(rawAscii);
        std::vector<uint8_t> resp;
        if (CallEngine(w.buf, resp) && !resp.empty()) {
            return resp[0] != 0;
        }
        return InProcess(false, [&](DictionaryEngine& d) { return d.IsLikelyEnglish(rawAscii); });
    }

    bool HasUserWord(const std::wstring& reading, const std::wstring& rawAscii) {
        AddyIpc::BinWriter w;
        w.Reserve(16 + (reading.size() + rawAscii.size()) * 2);
        w.WriteU8(AddyIpc::OP_HAS_USER_WORD);
        w.WriteWStr(reading);
        w.WriteWStr(rawAscii);
        std::vector<uint8_t> resp;
        if (CallEngine(w.buf, resp) && !resp.empty()) {
            return resp[0] != 0;
        }
        return InProcess(false, [&](DictionaryEngine& d) { return d.HasUserWord(reading, rawAscii); });
    }

    bool TryMixedSentenceConvert(const std::wstring& rawAscii, bool allowMsIme,
                                 std::wstring& outCanon, std::wstring& outExact, bool enableLearning = true) {
        AddyIpc::BinWriter w;
        w.Reserve(16 + rawAscii.size() * 2);
        w.WriteU8(AddyIpc::OP_TRY_MIXED);
        w.WriteWStr(rawAscii);
        w.WriteU8(allowMsIme ? 1 : 0);
        w.WriteU8(enableLearning ? 1 : 0);
        std::vector<uint8_t> resp;
        if (CallEngine(w.buf, resp) && !resp.empty()) {
            AddyIpc::BinReader r(resp.data(), resp.size());
            uint8_t ok = 0;
            if (r.ReadU8(ok) && r.ReadWStr(outCanon) && r.ReadWStr(outExact)) {
                return ok != 0;
            }
        }
        return InProcess(false, [&](DictionaryEngine& d) { return d.TryMixedSentenceConvert(rawAscii, allowMsIme, outCanon, outExact, enableLearning); });
    }

    std::vector<std::wstring> SegmentIntoClauses(const std::wstring& reading, bool allowMsIme) {
        AddyIpc::BinWriter w;
        w.Reserve(16 + reading.size() * 2);
        w.WriteU8(AddyIpc::OP_SEGMENT_CLAUSES);
        w.WriteWStr(reading);
        w.WriteU8(allowMsIme ? 1 : 0);
        std::vector<uint8_t> resp;
        if (CallEngine(w.buf, resp) && !resp.empty()) {
            AddyIpc::BinReader r(resp.data(), resp.size());
            uint32_t count = 0;
            if (r.ReadU32(count) && count <= 1000) {
                std::vector<std::wstring> segs;
                segs.reserve(count);
                bool ok = true;
                for (uint32_t i = 0; i < count; ++i) {
                    std::wstring s;
                    if (!r.ReadWStr(s)) { ok = false; break; }
                    segs.push_back(std::move(s));
                }
                if (ok) return segs;
            }
        }
        return InProcess(std::vector<std::wstring>{ reading }, [&](DictionaryEngine& d) { return d.SegmentIntoClauses(reading, allowMsIme); });
    }

    std::vector<CandidateItem> Convert(
        const std::wstring& reading,
        const std::wstring& rawAscii,
        bool useMsImeFallback,
        bool autoEnglishMix,
        int maxCandidates,
        bool autoCorrectTypo,
        bool enableLearning,
        bool enablePrediction = true,
        bool enableDynamicConvert = true,
        const std::wstring& prevContext = L"",
        const std::wstring& before = L"",          // v1.2.10: the whole text up to this clause (prevContext: the clause before it)
        const std::wstring& beforeReading = L"") { // v1.2.11: its reading, both in the pieces they were committed in (DictionaryEngine::kPiece)

        AddyIpc::BinWriter w;
        w.Reserve(52 + (reading.size() + rawAscii.size() + prevContext.size() + before.size()) * 2);
        w.WriteU8(AddyIpc::OP_CONVERT);
        w.WriteWStr(reading);
        w.WriteWStr(rawAscii);
        w.WriteU8(useMsImeFallback ? 1 : 0);
        w.WriteU8(autoEnglishMix ? 1 : 0);
        w.WriteI32(maxCandidates);
        w.WriteU8(autoCorrectTypo ? 1 : 0);
        w.WriteU8(enableLearning ? 1 : 0);
        w.WriteU8(enablePrediction ? 1 : 0);
        w.WriteU8(enableDynamicConvert ? 1 : 0);
        w.WriteWStr(prevContext);
        if (!before.empty()) { w.WriteWStr(before); w.WriteWStr(beforeReading); }
        std::vector<uint8_t> resp;
        if (CallEngine(w.buf, resp) && !resp.empty()) {
            AddyIpc::BinReader r(resp.data(), resp.size());
            std::vector<CandidateItem> cands;
            if (r.ReadCandidates(cands)) return cands;
        }
        return InProcess(AsTyped(reading), [&](DictionaryEngine& d) {
            return d.ConvertClause(reading, rawAscii, useMsImeFallback, autoEnglishMix,
                                   maxCandidates, autoCorrectTypo, enableLearning,
                                   enablePrediction, enableDynamicConvert, prevContext, before, beforeReading);
        });
    }

    using ConversionBatch = Addy::ConversionBatch;
    static bool UseCommittedPreview(const ConversionBatch& batch, std::wstring_view reading,
                                    std::wstring_view before, std::wstring_view beforeReading) {
        return Addy::UseCommittedPreview(batch, reading, before, beforeReading);
    }

    // Batched multi-clause segmentation + candidate generation in ONE single IPC round-trip!
    ConversionBatch SegmentAndConvertBatch(
        const std::wstring& reading,
        bool allowMsIme,
        int maxCandidates,
        bool autoCorrectTypo,
        bool enableLearning,
        bool enablePrediction = true,
        bool enableDynamicConvert = true,
        const std::wstring& prevContext = L"",
        const std::wstring& before = L"",          // v1.2.11: the sentence as far as it has been committed, and its reading
        const std::wstring& beforeReading = L"") {

        AddyIpc::BinWriter w;
        w.Reserve(56 + (reading.size() + prevContext.size() + before.size() + beforeReading.size()) * 2);
        w.WriteU8(AddyIpc::OP_SEGMENT_AND_CONVERT);
        w.WriteWStr(reading);
        w.WriteU8(allowMsIme ? 1 : 0);
        w.WriteI32(maxCandidates);
        w.WriteU8(autoCorrectTypo ? 1 : 0);
        w.WriteU8(enableLearning ? 1 : 0);
        w.WriteU8(enablePrediction ? 1 : 0);
        w.WriteU8(enableDynamicConvert ? 1 : 0);
        w.WriteWStr(prevContext);
        w.WriteWStr(before);
        w.WriteWStr(beforeReading);
        std::vector<uint8_t> resp;
        if (CallEngine(w.buf, resp) && !resp.empty()) {
            AddyIpc::BinReader r(resp.data(), resp.size());
            uint32_t count = 0;
            if (r.ReadU32(count) && count <= 1000) {
                std::vector<std::pair<std::wstring, std::vector<CandidateItem>>> out;
                out.reserve(count);
                bool ok = true;
                for (uint32_t i = 0; i < count; ++i) {
                    std::wstring sr;
                    std::vector<CandidateItem> cands;
                    if (!r.ReadWStr(sr) || !r.ReadCandidates(cands)) { ok = false; break; }
                    out.emplace_back(std::move(sr), std::move(cands));
                }
                if (ok) return out;
            }
        }
        return InProcess(ConversionBatch{{reading, AsTyped(reading)}}, [&](Addy::Engine& engine) {
            return Addy::ConvertSentence(engine, reading,
                {allowMsIme, maxCandidates, autoCorrectTypo, enableLearning, enablePrediction, enableDynamicConvert},
                {prevContext, before, beforeReading});
        });
    }

    // v1.2.10: `instead` = what was shown first, when the user took another candidate. Returns whether anything was learned.
    bool RecordLearning(const std::wstring& reading, const std::wstring& surface, const std::wstring& prevContext = L"", const std::wstring& instead = L"") {
        AddyIpc::BinWriter w;
        w.Reserve(28 + (reading.size() + surface.size() + prevContext.size() + instead.size()) * 2);
        w.WriteU8(AddyIpc::OP_RECORD_LEARNING);
        w.WriteWStr(reading);
        w.WriteWStr(surface);
        w.WriteWStr(prevContext);
        w.WriteWStr(instead);
        std::vector<uint8_t> resp;
        if (CallEngine(w.buf, resp)) return !resp.empty() && resp[0] != 0;
        return InProcess(false, [&](DictionaryEngine& d) { return d.RecordLearning(reading, surface, prevContext, instead); });
    }

    void UnlearnEntry(const std::wstring& reading, const std::wstring& surface, const std::wstring& prevContext = L"") {
        AddyIpc::BinWriter w;
        w.Reserve(24 + (reading.size() + surface.size() + prevContext.size()) * 2);
        w.WriteU8(AddyIpc::OP_UNLEARN_ENTRY);
        w.WriteWStr(reading);
        w.WriteWStr(surface);
        w.WriteWStr(prevContext);
        std::vector<uint8_t> resp;
        if (CallEngine(w.buf, resp)) return;
        InProcess(0, [&](DictionaryEngine& d) { d.UnlearnEntry(reading, surface, prevContext); return 0; });
    }

    void AdjustCandidatePref(const std::wstring& reading, const std::wstring& surface, int action) {
        AddyIpc::BinWriter w;
        w.Reserve(20 + (reading.size() + surface.size()) * 2);
        w.WriteU8(AddyIpc::OP_ADJUST_CAND_PREF);
        w.WriteWStr(reading);
        w.WriteWStr(surface);
        w.WriteI32(action);
        std::vector<uint8_t> resp;
        if (CallEngine(w.buf, resp)) return;
        InProcess(0, [&](DictionaryEngine& d) { d.AdjustCandidatePref(reading, surface, action); return 0; });
    }

    void LogHistory(const std::wstring& mode,
                    const std::wstring& rawKey,
                    const std::wstring& reading,
                    const std::wstring& committed,
                    const std::wstring& topCandidates,
                    const std::wstring& punctMode) {
        AddyIpc::BinWriter w;
        w.WriteU8(AddyIpc::OP_LOG_HISTORY);
        w.WriteWStr(SettingsManager::GetHostProcessName());
        w.WriteWStr(mode);
        w.WriteWStr(rawKey);
        w.WriteWStr(reading);
        w.WriteWStr(committed);
        w.WriteWStr(topCandidates);
        w.WriteWStr(punctMode);
        std::vector<uint8_t> resp;
        if (CallEngine(w.buf, resp)) return;
        SettingsManager::AppendConversionHistory(
            AddyIpc::ENGINE_VERSION, mode, rawKey, reading, committed, topCandidates, punctMode);
    }

    bool Ping(std::wstring& outVersion) {
        std::vector<uint8_t> req = { AddyIpc::OP_PING };
        std::vector<uint8_t> resp;
        if (CallEngine(req, resp) && !resp.empty()) {
            AddyIpc::BinReader r(resp.data(), resp.size());
            uint8_t ok = 0;
            if (r.ReadU8(ok) && r.ReadWStr(outVersion)) return ok != 0;
        }
        return false;
    }

private:
    HINSTANCE _hInst = nullptr;
    HANDLE _hPipe = INVALID_HANDLE_VALUE;
    ULONGLONG _lastLaunchAttempt = 0;
    std::unique_ptr<DictionaryEngine> _fallback;
    unsigned _inProcessDepth = 0;

    void ClosePipe() {
        if (_hPipe != INVALID_HANDLE_VALUE) {
            CloseHandle(_hPipe);
            _hPipe = INVALID_HANDLE_VALUE;
        }
    }

    static std::vector<CandidateItem> AsTyped(const std::wstring& reading) {
        CandidateItem c;
        c.text = reading;
        return { c };
    }

    // v1.2.10: asks the engine inside this program (the user's: Word, a browser ...). No exception may get out of here.
    template <class R, class F> R InProcess(R otherwise, F ask) {
        struct Scope {
            unsigned& depth;
            explicit Scope(unsigned& d): depth(d) { ++depth; }
            ~Scope() { --depth; }
        } guard(_inProcessDepth);
        try {
            return ask(Fallback());
        } catch (...) {
            if (_fallback) _fallback->ClearLeft();
            return otherwise;
        }
    }

    DictionaryEngine& Fallback() {
        if (!_fallback) {
            auto local = std::make_unique<DictionaryEngine>();
            local->EnsureLoaded(_hInst);
            _fallback = std::move(local);
        }
        return *_fallback;
    }

    std::wstring GetEngineExePath() const {
        if (_hInst) {
            wchar_t dllPath[MAX_PATH] = {};
            if (GetModuleFileNameW(_hInst, dllPath, MAX_PATH) > 0) {
                std::wstring p(dllPath);
                size_t pos = p.find_last_of(L"\\/");
                if (pos != std::wstring::npos) {
                    std::wstring cand = p.substr(0, pos + 1) + L"AddyIME.Engine.exe";
                    if (GetFileAttributesW(cand.c_str()) != INVALID_FILE_ATTRIBUTES) {
                        return cand;
                    }
                }
            }
        }
        wchar_t pf[MAX_PATH] = {};
        if (SUCCEEDED(SHGetFolderPathW(nullptr, CSIDL_PROGRAM_FILES, nullptr, 0, pf))) {
            std::wstring cand = std::wstring(pf) + L"\\Addy IME\\AddyIME.Engine.exe";
            if (GetFileAttributesW(cand.c_str()) != INVALID_FILE_ATTRIBUTES) {
                return cand;
            }
        }
        return L"";
    }

    bool TryLaunchEngine() {
        ULONGLONG now = GetTickCount64();
        if (_lastLaunchAttempt != 0 && (now - _lastLaunchAttempt) < 3000) {
            return false;
        }
        _lastLaunchAttempt = now;

        std::wstring exe = GetEngineExePath();
        if (exe.empty()) return false;

        STARTUPINFOW si = {};
        si.cb = sizeof(si);
        si.dwFlags = STARTF_USESHOWWINDOW;
        si.wShowWindow = SW_HIDE;
        PROCESS_INFORMATION pi = {};
        std::wstring cmd = L"\"" + exe + L"\"";
        if (CreateProcessW(exe.c_str(), &cmd[0], nullptr, nullptr, FALSE,
                           CREATE_NO_WINDOW | DETACHED_PROCESS, nullptr, nullptr, &si, &pi)) {
            CloseHandle(pi.hThread);
            CloseHandle(pi.hProcess);
            return true;
        }
        return false;
    }

    HANDLE OpenPipeOnce() {
        HANDLE h = CreateFileW(
            AddyIpc::PIPE_NAME,
            GENERIC_READ | GENERIC_WRITE,
            0, nullptr, OPEN_EXISTING, 0, nullptr);
        if (h == INVALID_HANDLE_VALUE && GetLastError() == ERROR_PIPE_BUSY) {
            if (WaitNamedPipeW(AddyIpc::PIPE_NAME, 50)) {
                h = CreateFileW(
                    AddyIpc::PIPE_NAME,
                    GENERIC_READ | GENERIC_WRITE,
                    0, nullptr, OPEN_EXISTING, 0, nullptr);
            }
        }
        return h;
    }

    bool EnsureConnected() {
        if (_hPipe != INVALID_HANDLE_VALUE) return true;

        _hPipe = OpenPipeOnce();
        if (_hPipe != INVALID_HANDLE_VALUE) return true;

        // Engine not running (or just restarted by installer) -> auto-launch and wait briefly
        if (TryLaunchEngine()) {
            for (int i = 0; i < 6; ++i) {
                WaitNamedPipeW(AddyIpc::PIPE_NAME, 60);
                _hPipe = OpenPipeOnce();
                if (_hPipe != INVALID_HANDLE_VALUE) return true;
                Sleep(25);
            }
        }
        return false;
    }

    bool CallEngine(const std::vector<uint8_t>& req, std::vector<uint8_t>& resp) {
        for (int attempt = 0; attempt < 2; ++attempt) {
            if (!EnsureConnected()) return false;
            if (AddyIpc::SendFrame(_hPipe, req) && AddyIpc::RecvFrame(_hPipe, resp)) {
                // Release mappings after the shared engine recovers. A COM
                // callback can re-enter the client during local conversion.
                if (!_inProcessDepth && _fallback) _fallback.reset();
                return true;
            }
            // Broken pipe (e.g. hot-update restarted AddyIME.Engine.exe): close & reconnect immediately!
            ClosePipe();
        }
        return false;
    }
};
