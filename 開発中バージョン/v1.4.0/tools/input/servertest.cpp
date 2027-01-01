// Talks to a private engine server through EngineClient.h, as the text service does (input.py server).
#include <windows.h>
#include <shlobj.h>
#include "EngineClient.h"
#include <cstdio>
#include <fstream>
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
int wmain(int argc, wchar_t** argv) {
    SetConsoleOutputCP(CP_UTF8);
    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    EngineClient c;
    const auto live = [&](const wchar_t* reading, const wchar_t* raw, const wchar_t* expected) {
        const auto result = c.SegmentAndConvertBatch(reading, false, 9, true, false, true, true, L"");
        const auto words = c.Convert(reading, raw, false, true, 9, true, false, true, true, L"");
        Check("live single-clause preview", result.size() == 1 && !words.empty() && words[0].text == expected,
              U(reading) + " -> " + (words.empty() ? "-" : U(words[0].text)));
    };
    const auto liveChecks = [&]() {
        live(L"3じ", L"3ji", L"3時");
        live(L"10にち", L"10nichi", L"10日");
        live(L"ぎんこうの", L"ginkouno", L"銀行の");
        const auto follow = [&](const wchar_t* text, const wchar_t* kana,
                                const wchar_t* next, const wchar_t* expected) {
            const auto parts = c.SegmentAndConvertBatch(next, false, 9, true, false, true, true, text, text, kana);
            const bool ready = EngineClient::UseCommittedPreview(parts, next, text, kana);
            const auto result = ready ? parts.front().second.front().text : L"";
            Check("live continuation", ready && result==expected, U(text) + " | " + U(next) + " -> " + U(result));
        };
        follow(L"写真を", L"しゃしんを", L"とる", L"撮る");
        follow(L"休みを", L"やすみを", L"とる", L"取る");
        follow(L"写真を", L"しゃしんを", L"とる", L"撮る");
        follow(L"銀行の", L"ぎんこうの", L"こうざ", L"口座");
        follow(L"英語の", L"えいごの", L"こうざ", L"講座");
        follow(L"音楽を", L"おんがくを", L"きく", L"聴く");
        follow(L"ピアノの演奏を", L"ぴあののえんそうを", L"きいた", L"聴いた");
        const auto no = [](const std::wstring& r, const std::wstring& l, const std::wstring& k) {
            EngineClient::ConversionBatch b{{r,{CandidateItem{r}}}};
            return !EngineClient::UseCommittedPreview(b,r,l,k);
        };
        Check("keep raw-key previews after a break", no(L"きく",L"",L"") &&
              no(L"きく",L"音楽を",L"") && no(L"きく",L"音楽。",L"おんがく。") &&
              no(L"3じ",L"今",L"いま") && no(L"abc",L"今",L"いま"), "");
    };
    if (argc == 2 && std::wstring(argv[1]) == L"--fallback") {
        // input.py has already stopped the private server. The test build
        // disables automatic launch and points the DLL at the local tables.
        c.EnsureLoaded(GetModuleHandleW(nullptr));
        std::wstring text;
        for (const auto& p : c.SegmentAndConvertBatch(L"あめがふってあめがとけた", false, 9, true, false, true, true, L""))
            text += p.second.empty() ? p.first : p.second[0].text;
        Check("in-process conversion", c.fallbackUsed > 0 && text == L"雨が降って飴が溶けた", U(text));
        text.clear();
        for (const auto& p : c.SegmentAndConvertBatch(L"はしとった", false, 9, true, false, true, true, L""))
            text += p.second.empty() ? p.first : p.second[0].text;
        Check("in-process short expression", text == L"箸取った", U(text));
        text.clear();
        for (const auto& p : c.SegmentAndConvertBatch(L"かぎない", false, 9, true, false, true, true, L""))
            text += p.second.empty() ? p.first : p.second[0].text;
        Check("in-process v136 short expression", text == L"鍵ない", U(text));
        liveChecks();
        const auto reset=c.Convert(L"いとうさんは",L"いとうさんは",false,false,9,true,true,false,false,L"担当の");
        Check("reading reset survives restart", !reset.empty() && reset.front().text==L"伊藤さんは",
              reset.empty() ? "-" : U(reset.front().text));
        printf("%d of %d local checks failed\n",bad,all);
        return bad;
    }
    std::wstring ver;
    bool up = false;
    const auto start=GetTickCount64();
    for (int i = 0; i < 400 && !up; ++i) { up = c.Ping(ver); if (!up) Sleep(25); }
    Check("ping", up, U(ver));
    printf("client startup until ping %llu ms\n", GetTickCount64()-start);
    if (!up) return bad;
    const auto batch = [&](const wchar_t* r, const wchar_t* left = L"", bool learn = true) { std::wstring t; for (const auto& x : c.SegmentAndConvertBatch(r, false, 9, true, learn, true, true, left)) t += x.second.empty() ? x.first : x.second[0].text; return t; };
    const auto is = [&](const char* name, const std::wstring& got, const std::wstring& want) { Check(name, got == want, U(got) + (got == want ? "" : "  (expected " + U(want) + ")")); };
    is("engine version", ver, AddyIpc::ENGINE_VERSION);
    liveChecks();
    printf("client startup through first previews %llu ms\n", GetTickCount64()-start);
    is("short question", batch(L"いつきた？"), L"いつ来た？");
    is("invitation", batch(L"いえにおいで"), L"家においで");
    is("put down", batch(L"いえにおいて"), L"家に置いて");
    is("voiced ending", batch(L"えきへいそいで！"), L"駅へ急いで！");
    is("short expression with omitted particle", batch(L"かぎない"), L"鍵ない");
    is("location context", batch(L"むすこがにっこうにいった"), L"息子が日光に行った");
    is("short noun and verb", batch(L"はみせて"), L"歯見せて");
    is("avoid an overcorrection", batch(L"いいたくない"), L"言いたくない");
    is("omitted particle", batch(L"しごとはいった"), L"仕事入った");
    is("reply", batch(L"うんそうだね"), L"うんそうだね");
    is("retain a standalone term", batch(L"えんかく"), L"遠隔");
    is("short reply", batch(L"もうでる"), L"もう出る");
    is("short predicate", batch(L"ふつうになる"), L"普通になる");
    is("contextual predicate", batch(L"でんわがふつうだ"), L"電話が不通だ");
    is("same reading with two meanings", batch(L"ふるいはしをわたってはしをかった"), L"古い橋を渡って箸を買った");
    is("same reading with the same meaning", batch(L"はしをわたってはしをわたる"), L"橋を渡って橋を渡る");
    is("two identical readings", batch(L"あめがふってあめがとけた"), L"雨が降って飴が溶けた");
    const auto again = c.Convert(L"あめが", L"あめが", false, false, 9, true, false, true, true,
                                 L"降って", L"雨が\x1f降って", L"あめが\x1fふって");
    Check("refresh the second occurrence", !again.empty() && again[0].text == L"飴が", again.empty() ? "-" : U(again[0].text));
    const auto firstAme = [](EngineClient& client, int limit = 9) {
        const auto words = client.Convert(L"あめが", L"あめが", false, false, limit, true, false, true, true, L"");
        return words.empty() ? std::wstring() : words[0].text;
    };
    is("first context", firstAme(c), L"雨が");
    is("reverse order", batch(L"あめがとけてあめがふった"), L"飴が溶けて雨が降った");
    is("same request, other context", firstAme(c), L"飴が");
    batch(L"あめがふってあめがとけた");
    is("cached batch, cached clause", firstAme(c), L"雨が");
    is("cached batch, new clause request", firstAme(c, 10), L"雨が");
    {
        EngineClient other;
        other.SegmentAndConvertBatch(L"あめがとけてあめがふった", false, 9, true, true, true, true, L"");
        is("another pipe", firstAme(other, 11), L"飴が");
        is("original pipe retains its context", firstAme(c, 12), L"雨が");
        Check("second pipe connected", other.fallbackUsed == 0, std::to_string(other.fallbackUsed));
    }
    is("different contexts, learning off", batch(L"ぎんこうのこうざをひらいてえいごのこうざをうける", L"", false), L"銀行の口座を開いて英語の講座を受ける");
    is("given name", batch(L"まなぶくんとあそぶ"), L"学くんと遊ぶ");
    Check("learn a complete name", c.RecordLearning(L"まなぶくん", L"学君", L"", L"学くん"), "");
    is("learned joined name", batch(L"まなぶくん"), L"学君");
    is("joined name with learning off", batch(L"まなぶくん", L"", false), L"学くん");
    c.UnlearnEntry(L"まなぶくん", L"学君", L"");
    is("spoken initialism", batch(L"ぴーてぃーえーのかいぎ"), L"PTAの会議");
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
    is("joined short expression", batch(L"おはしとる"), L"お箸取る");
    Check("choose a whole short expression", c.RecordLearning(L"おはしとる", L"お箸とる", L"", L"お箸取る"), "");
    is("skip the joined choice with learning disabled", batch(L"おはしとる", L"", false), L"お箸取る");
    is("restore the joined choice", batch(L"おはしとる"), L"お箸とる");
    c.UnlearnEntry(L"おはしとる", L"お箸とる", L"");
    is("undo a joined choice", batch(L"おはしとる"), L"お箸取る");
    // an older DLL: no trailing fields
    { AddyIpc::BinWriter w; w.WriteU8(AddyIpc::OP_RECORD_LEARNING); w.WriteWStr(L"いとうさんは"); w.WriteWStr(L"井藤さんは"); w.WriteWStr(L""); std::vector<uint8_t> r; ok = Raw(w.buf, r); Check("older DLL: commit", ok && !r.empty(), ""); }
    is("older DLL taught nothing", batch(L"いとうさんとはなす"), L"伊藤さんと話す");
    { AddyIpc::BinWriter w; w.WriteU8(AddyIpc::OP_TRY_MIXED); w.WriteWStr(L"LINEdehenji"); w.WriteU8(0); std::vector<uint8_t> r; ok = Raw(w.buf, r); AddyIpc::BinReader q(r.data(), r.size()); uint8_t f = 0; std::wstring x, y; ok = ok && q.ReadU8(f) && q.ReadWStr(x) && q.ReadWStr(y); Check("older DLL: english word", ok && f && x == L"LINEで返事", U(x)); }
    { AddyIpc::BinWriter w; w.WriteU8(AddyIpc::OP_CONVERT); w.WriteWStr(L"ふくを"); w.WriteWStr(L"ふくを"); w.WriteU8(0); w.WriteU8(0); w.WriteI32(9); w.WriteU8(1); w.WriteU8(1); w.WriteU8(1); w.WriteU8(1); w.WriteWStr(L""); std::vector<uint8_t> r; ok = Raw(w.buf, r); AddyIpc::BinReader q(r.data(), r.size()); std::vector<CandidateItem> cs; ok = ok && q.ReadCandidates(cs) && !cs.empty(); Check("older DLL: clause", ok, ok ? U(cs[0].text) : "-"); }
    Check("never fell back to the engine in the DLL", c.fallbackUsed == 0, std::to_string(c.fallbackUsed));
    // All destructive tests are confined to the disposable profile made by input.py.
    const auto* data=_wgetenv(L"ADDY_DATA");
    if (!data || std::wstring(data).find(L"server-")==std::wstring::npos ||
        SettingsManager::GetDataDir()!=std::wstring(data)+L"\\AddyIME") return 99;
    {
        const auto file=SettingsManager::GetUserDictPath();
        Check("user key is absent", !c.HasUserWord(L"きゃっしゅれい",L""), "");
        { std::ofstream f(file.c_str(),std::ios::binary); f << U(L"きゃっしゅれい\t試験単語\nはし\t試験橋\t名詞\t\t\t試験\n"); }
        Sleep(600);
        Check("user key added externally", c.HasUserWord(L"きゃっしゅれい",L""), "");
        const auto personal=c.Convert(L"はし",L"hashi",false,true,9,true,false);
        Check("personal entry before Addy dictionary", !personal.empty() &&
              personal[0].isUserWord && personal[0].text == L"試験橋", personal.empty()?"-":U(personal[0].text));
        Check("delete private user dictionary", DeleteFileW(file.c_str())!=0,"");
        Sleep(600);
        Check("drop cached user key", !c.HasUserWord(L"きゃっしゅれい",L""), "");
        const auto surname=[&](const std::wstring& prev=L"") {
            const auto a=c.Convert(L"いとうさんは",L"いとうさんは",false,false,9,true,true,false,false,prev);
            return a.empty()?std::wstring():a.front().text;
        };
        c.AdjustCandidatePref(L"いとうさんは",L"伊東さんは",1);
        is("cache a pinned choice", surname(), L"伊東さんは");
        Check("delete private preferences",DeleteFileW(SettingsManager::GetCandPrefsPath().c_str())!=0,"");
        Sleep(600);
        is("forget cached pin", surname(), L"伊藤さんは");
        Check("record a contextual choice", c.RecordLearning(L"いとうさんは", L"伊東さんは", L"担当の", L"伊藤さんは"), "");
        is("cache the learned choice", surname(), L"伊東さんは");
        is("cache the learned pair", surname(L"担当の"), L"伊東さんは");
        Check("delete private unigram",DeleteFileW(SettingsManager::GetLearningPath().c_str())!=0,"");
        Sleep(600);
        is("forget cached choice", surname(), L"伊藤さんは");
        is("retain the independent pair", surname(L"担当の"), L"伊東さんは");
        Check("delete private pair",DeleteFileW(SettingsManager::GetBigramLearningPath().c_str())!=0,"");
        Sleep(600);
        is("forget cached pair", surname(L"担当の"), L"伊藤さんは");
        Check("learn before a reading reset",c.RecordLearning(L"いとうさんは",L"伊東さんは",L"担当の",L"伊藤さんは"),"");
        Check("another context",c.RecordLearning(L"いとうさんは",L"井藤さんは",L"総務の",L"伊藤さんは"),"");
        Check("unrelated reading",c.RecordLearning(L"まなぶくん",L"学君",L"同僚の",L"学くん"),"");
        const auto pairs=SettingsManager::GetBigramLearningPath();
        const auto kept=[&](const std::wstring& term) {
            std::ifstream file(pairs.c_str(),std::ios::binary);
            const std::string entries{std::istreambuf_iterator<char>(file),std::istreambuf_iterator<char>()};
            return entries.find(U(term))!=std::string::npos;
        };
        c.AdjustCandidatePref(L"いとうさんは",L"井藤さんは",-2);
        Check("hide removes only the requested spelling",!kept(L"井藤さんは") && kept(L"伊東さんは") && kept(L"学君"),"");
        c.AdjustCandidatePref(L"いとうさんは",L"伊東さんは",0);
        Check("reset removes the reading from all pairs",!kept(L"いとうさんは") && kept(L"学君"),"");
        is("reset is immediate", surname(L"担当の"), L"伊藤さんは");
        Check("learn before lowering a choice",c.RecordLearning(L"いとうさんは",L"伊東さんは",L"担当の",L"伊藤さんは"),"");
        c.AdjustCandidatePref(L"いとうさんは",L"伊東さんは",-1);
        Check("lowering a choice removes its pair",!kept(L"いとうさんは") && kept(L"学君"),"");
        c.AdjustCandidatePref(L"いとうさんは",L"伊東さんは",0);
        c.UnlearnEntry(L"まなぶくん",L"学君",L"同僚の");
        Check("undo removes the pair",!kept(L"学君"),"");
        c.AdjustCandidatePref(L"いとうさんは",L"伊東さんは",1);
        Check("delete then write before polling",DeleteFileW(SettingsManager::GetCandPrefsPath().c_str())!=0,"");
        c.AdjustCandidatePref(L"はし",L"橋",1);
        is("preference write after a clear", surname(), L"伊藤さんは");
        c.AdjustCandidatePref(L"はし",L"橋",0);
        c.RecordLearning(L"いとうさんは",L"伊東さんは",L"担当の",L"伊藤さんは");
        Check("set up restart test",kept(L"伊東さんは"),"");
        c.AdjustCandidatePref(L"いとうさんは",L"伊東さんは",0);
        Check("profile changes used IPC only",c.fallbackUsed==0,"");
        c.EnsureLoaded(GetModuleHandleW(nullptr));
        c.forceLocalForTest();
        Check("unmap local copy after reconnection",c.hasLocalForTest() && c.Ping(ver) && !c.hasLocalForTest(),"");
    }
    printf("%d of %d checks failed\n", bad, all);
    return bad;
}
