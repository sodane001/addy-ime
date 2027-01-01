// Real EngineClient wire compatibility, compiled once per arch and header set.
// interop138.py builds it against temporary headers and controls the phases.
#include <windows.h>
#include <shlobj.h>
#include "EngineClient.h"
#include <cstdio>
#include <cwchar>
#include <fstream>
#include <string>

static bool released(int phase) {
    const auto file = L"phase-" + std::to_wstring(phase);
    return GetFileAttributesW(file.c_str()) != INVALID_FILE_ATTRIBUTES;
}

static int test(int id, int count) {
    if (!std::wcsstr(AddyIpc::PIPE_NAME, L"AddyIME_Test_") || !_wgetenv(L"ADDY_DATA")) return 2;
    EngineClient client;
    for (int phase = 0; phase < 3; ++phase) {
        const auto deadline = GetTickCount64() + 90000;
        while (!released(phase)) {
            if (GetTickCount64() > deadline) return 3;
            Sleep(10);
        }
        const auto wanted = phase == 0 ? L"1.3.7" : L"1.3.8";
        std::wstring version;
        while (!client.Ping(version)) {
            if (GetTickCount64() > deadline) return 4;
            Sleep(10);
        }
        if (version != wanted) return 5;
        const auto batch = [&](const wchar_t* reading, int limit, const wchar_t* text=L"", const wchar_t* kana=L"") {
            std::wstring result, joined;
            for (const auto& item : client.SegmentAndConvertBatch(reading, false, limit, true, false, true, true,
                                                                  text, text, kana)) {
                joined += item.first;
                result += item.second.empty() ? item.first : item.second.front().text;
            }
            return joined == reading ? result : std::wstring{};
        };
        int errors = 0;
        for (int i = 0; i < count; ++i) {
            const auto check = [&](bool ok, const char* label) {
                if (!ok && ++errors < 6) std::fprintf(stderr, "client %d phase %d iteration %d failed %s\n",
                                                     id, phase, i, label);
            };
            const bool reverse = ((i + id) & 1) != 0;
            const int limit = 5 + (i + id) % 5;
            check(batch(reverse ? L"あめがとけてあめがふった" : L"あめがふってあめがとけた", limit) ==
                  (reverse ? L"飴が溶けて雨が降った" : L"雨が降って飴が溶けた"), "batch");
            // Give another process an opportunity to convert the opposite sense.
            if (i % 3 == 0) Sleep(1);
            const auto words = client.Convert(L"あめが", L"あめが", false, false, limit + 1,
                                              true, false, true, true, L"");
            check(!words.empty() && words[0].text == (reverse ? L"飴が" : L"雨が"), "per-client context");
            const bool bank = ((i/2 + id) & 1) == 0;
            check(batch(L"こうざ", limit, bank ? L"銀行の" : L"英語の",
                        bank ? L"ぎんこうの" : L"えいごの") == (bank ? L"口座" : L"講座"), "prior commit");
            check(batch(L"れんらくない", limit) == (phase ? L"連絡ない" : L"連絡内"), "version result");
            check(client.Ping(version) && version == wanted, "version");
        }
        std::printf("phase=%d checks=%d errors=%d local=%d\n", phase, 5*count, errors, client.fallbackUsed);
        std::fflush(stdout);
        if (errors || client.fallbackUsed) return 6;
        std::ofstream marker("done-" + std::to_string(phase) + "-" + std::to_string(id));
        if (!marker) return 7;
    }
    return 0;
}

int wmain(int argc, wchar_t** argv) {
    if (argc != 3 || _wtoi(argv[2]) < 1 || _wtoi(argv[2]) > 5000) return 2;
    if (FAILED(CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED))) return 1;
    const int code = test(_wtoi(argv[1]), _wtoi(argv[2]));
    CoUninitialize();
    return code;
}
