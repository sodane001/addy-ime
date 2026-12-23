// Talks to a private engine server through EngineClient.h, as the text service does (input.py server).
#include <windows.h>
#include <shlobj.h>
#include "EngineClient.h"
#include <cstdio>
#include <string>
static std::string U(const std::wstring& w) { int n = WideCharToMultiByte(CP_UTF8, 0, w.data(), (int)w.size(), nullptr, 0, nullptr, nullptr); std::string s(n, '\0'); if (n) WideCharToMultiByte(CP_UTF8, 0, w.data(), (int)w.size(), &s[0], n, nullptr, nullptr); return s; }
static int bad = 0, all = 0;
static void Check(const char* name, bool ok, const std::string& got) { ++all; if (!ok) ++bad; printf("%s %s: %s\n", ok ? "ok  " : "FAIL", name, got.c_str()); }
static bool Raw(const std::vector<uint8_t>& req, std::vector<uint8_t>& resp) { // a message as an older DLL sends it
    HANDLE h = CreateFileW(AddyIpc::PIPE_NAME, GENERIC_READ | GENERIC_WRITE, 0, nullptr, OPEN_EXISTING, 0, nullptr);
    if (h == INVALID_HANDLE_VALUE) { WaitNamedPipeW(AddyIpc::PIPE_NAME, 500); h = CreateFileW(AddyIpc::PIPE_NAME, GENERIC_READ | GENERIC_WRITE, 0, nullptr, OPEN_EXISTING, 0, nullptr); }
    if (h == INVALID_HANDLE_VALUE) return false;
    const bool ok = AddyIpc::SendFrame(h, req) && AddyIpc::RecvFrame(h, resp);
    CloseHandle(h);
    return ok;
}
int wmain() {
    SetConsoleOutputCP(CP_UTF8);
    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    EngineClient c;
    std::wstring ver;
    bool up = false;
    for (int i = 0; i < 100 && !up; ++i) { up = c.Ping(ver); if (!up) Sleep(100); }
    Check("ping", up, U(ver));
    const auto batch = [&](const wchar_t* r, const wchar_t* left = L"", bool learn = true) { std::wstring t; for (const auto& x : c.SegmentAndConvertBatch(r, false, 9, true, learn, true, true, left)) t += x.second.empty() ? x.first : x.second[0].text; return t; };
    const auto is = [&](const char* name, const std::wstring& got, const std::wstring& want) { Check(name, got == want, U(got) + (got == want ? "" : "  (expected " + U(want) + ")")); };
    is("sentence", batch(L"きょうはあさからほんとうにあつい"), L"今日は朝から本当に暑い");
    is("sentence with digits", batch(L"3じにえきのまえであう"), L"3時に駅の前で会う");
    is("sentence after a finished one", batch(L"あついおちゃがのみたい", L"今日は寒い。"), L"熱いお茶が飲みたい");
    std::wstring a, b;
    bool ok = c.TryMixedSentenceConvert(L"Windows11ninaosu", false, a, b);
    Check("english word", ok && a == L"Windows11に直す", U(a));
    ok = c.TryMixedSentenceConvert(L"3jiniZoomdekaigi", false, a, b, false);
    Check("english word, learning off", ok && a == L"3時にZoomで会議", U(a));
    auto v = c.Convert(L"ふくをあらう", L"ふくをあらう", false, false, 9, true, true, true, true, L"天気がいいので", L"今日は天気がいいので");
    Check("clause cut again", !v.empty() && v[0].text == L"服を洗う", v.empty() ? "-" : U(v[0].text));
    is("half-typed word (v1.2.9 stopped here)", batch(L"ごけんと").empty() ? L"empty" : L"answered", L"answered");
    Check("... the server is still there", c.Ping(ver), U(ver));
    Check("a capital by mistake", !c.IsLikelyEnglish(L"Kyouhasamui") && !c.TryMixedSentenceConvert(L"Kyouhasamui", false, a, b, false), "");
    // learning
    v = c.Convert(L"いとうさんは", L"いとうさんは", false, false, 9, true, true);
    std::wstring first = v.empty() ? L"" : v[0].text; bool has = false;
    for (const auto& x : v) has |= x.text == L"伊東さんは";
    Check("candidates", first == L"伊藤さんは" && has, U(first) + ", " + std::to_string(v.size()) + " candidates");
    Check("accepted as shown: nothing learned", !c.RecordLearning(L"いとうさんは", L"伊藤さんは", L""), "");
    Check("a choice is learned", c.RecordLearning(L"いとうさんは", L"伊東さんは", L"", L"伊藤さんは"), "");
    is("learned name", batch(L"いとうさんとはなす"), L"伊東さんと話す");
    is("learning switched off", batch(L"いとうさんとはなす", L"", false), L"伊藤さんと話す");
    c.UnlearnEntry(L"いとうさんは", L"伊東さんは", L"");
    is("taken back", batch(L"いとうさんとはなす"), L"伊藤さんと話す");
    // an older DLL: no trailing fields
    { AddyIpc::BinWriter w; w.WriteU8(AddyIpc::OP_RECORD_LEARNING); w.WriteWStr(L"いとうさんは"); w.WriteWStr(L"井藤さんは"); w.WriteWStr(L""); std::vector<uint8_t> r; ok = Raw(w.buf, r); Check("older DLL: commit", ok && !r.empty(), ""); }
    is("older DLL taught nothing", batch(L"いとうさんとはなす"), L"伊藤さんと話す");
    { AddyIpc::BinWriter w; w.WriteU8(AddyIpc::OP_TRY_MIXED); w.WriteWStr(L"LINEdehenji"); w.WriteU8(0); std::vector<uint8_t> r; ok = Raw(w.buf, r); AddyIpc::BinReader q(r.data(), r.size()); uint8_t f = 0; std::wstring x, y; ok = ok && q.ReadU8(f) && q.ReadWStr(x) && q.ReadWStr(y); Check("older DLL: english word", ok && f && x == L"LINEで返事", U(x)); }
    { AddyIpc::BinWriter w; w.WriteU8(AddyIpc::OP_CONVERT); w.WriteWStr(L"ふくを"); w.WriteWStr(L"ふくを"); w.WriteU8(0); w.WriteU8(0); w.WriteI32(9); w.WriteU8(1); w.WriteU8(1); w.WriteU8(1); w.WriteU8(1); w.WriteWStr(L""); std::vector<uint8_t> r; ok = Raw(w.buf, r); AddyIpc::BinReader q(r.data(), r.size()); std::vector<CandidateItem> cs; ok = ok && q.ReadCandidates(cs) && !cs.empty(); Check("older DLL: clause", ok, ok ? U(cs[0].text) : "-"); }
    Check("never fell back to the engine in the DLL", c.fallbackUsed == 0, std::to_string(c.fallbackUsed));
    printf("%d of %d checks failed\n", bad, all);
    return bad;
}
