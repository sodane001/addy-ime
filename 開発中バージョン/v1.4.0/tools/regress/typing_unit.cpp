// Addy IME v1.2.10: unit tests of what the text service asks the engine for: sentences with digits and English words, the text before
// the sentence, clauses cut anew, the candidate list, personal learning, and texts typed key by key.
//
//   typing_unit <dictDir> <empty work folder> <report.txt>        (exit code 1 when a check fails)
//
// Personal files are read and written below <work folder>\AddyIME only, never below %LOCALAPPDATA% (see SimFolder).
// The report is UTF-8: one "PASS/FAIL  name   -> detail" line per check and a SUMMARY line.
#include <windows.h>
#include <shlobj.h>
#include <string>
static std::wstring g_data;
static HRESULT WINAPI SimFolder(HWND h, int id, HANDLE t, DWORD f, LPWSTR out) {
    if ((id & 0xff) == CSIDL_LOCAL_APPDATA) { wcscpy(out, g_data.c_str()); return S_OK; }
    return SHGetFolderPathW(h, id, t, f, out);
}
#define SHGetFolderPathW SimFolder
#include "Dictionary.h"
#include <fstream>
#include <stdexcept>

static std::string U(const std::wstring& w) { return SettingsManager::WideToUtf8(w); }
static std::ofstream g_rep;
static int g_pass = 0, g_fail = 0;
static void Line(const std::string& s) { g_rep << s << "\n"; g_rep.flush(); }
static void Check(bool ok, const std::string& name, const std::string& detail = "") {
    ++(ok ? g_pass : g_fail);
    Line((ok ? "PASS  " : "FAIL  ") + name + (detail.empty() ? "" : "   -> " + detail));
}
static void Is(const std::string& name, const std::wstring& got, const std::wstring& want) {
    Check(got == want, name + " " + U(want), got == want ? "" : U(got));
}

// The live preview and the space key: cut into clauses, convert one after another (EngineServer.cpp, OP_SEGMENT_AND_CONVERT).
static std::wstring Sentence(DictionaryEngine& d, const std::wstring& reading, const std::wstring& left = L"", bool learn = false) {
    std::wstring text, prev = left;
    d.leftText = left;
    size_t index = 0;
    for (const auto& s : d.SegmentIntoClauses(reading, false, learn)) {
        const auto c = d.Convert(s, s, false, false, 9, true, learn, true, true, prev, index++);
        prev = c.empty() ? s : c[0].text;
        text += prev;
    }
    d.leftText.clear();
    return text;
}
static std::vector<CandidateItem> One(DictionaryEngine& d, const std::wstring& reading, bool learn = false, const std::wstring& prev = L"") {
    d.SegmentIntoClauses(L"", false);
    return d.ConvertClause(reading, reading, false, false, 9, true, learn, true, true, prev, prev);
}
static std::wstring Mixed(DictionaryEngine& d, const std::wstring& raw) {
    std::wstring a, b;
    return d.TryMixedSentenceConvert(raw, false, a, b, false) ? a : L"(no English word)";
}
static size_t Place(const std::vector<CandidateItem>& c, const std::wstring& t) { // 1 = first, 0 = not in the list
    for (size_t i = 0; i < c.size(); ++i) if (c[i].text == t) return i + 1;
    return 0;
}
static std::string List(const std::vector<CandidateItem>& c, size_t n = 9) {
    std::string s;
    for (size_t i = 0; i < c.size() && i < n; ++i) s += (i ? "/" : "") + U(c[i].text);
    return s;
}
static void Wipe() { for (const wchar_t* f : { L"learning.tsv", L"bigram_learning.tsv", L"cand_prefs.tsv", L"user_dict.tsv" }) DeleteFileW((g_data + L"\\AddyIME\\" + f).c_str()); }
static void WriteFileUtf8(const wchar_t* name, const std::string& s) { std::ofstream f((g_data + L"\\AddyIME\\" + name).c_str(), std::ios::binary); f << s; }
static bool Exists(const wchar_t* name) { return GetFileAttributesW((g_data + L"\\AddyIME\\" + name).c_str()) != INVALID_FILE_ATTRIBUTES; }

int wmain(int argc, wchar_t** argv) {
    if (argc < 4) { fputs("typing_unit <dictDir> <empty work folder> <report.txt>\n", stderr); return 2; }
    std::wstring dir = argv[1];
    if (dir.back() != L'\\') dir += L'\\';
    g_data = argv[2];
    g_rep.open(argv[3], std::ios::binary);
    CreateDirectoryW(g_data.c_str(), nullptr);
    CreateDirectoryW((g_data + L"\\AddyIME").c_str(), nullptr);
    Wipe();
    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    const auto open = [&](DictionaryEngine& d) {
        return d.OpenMappedDictsFromPaths(dir + L"addy_dict.bin", dir + L"addy_en.bin", dir + L"addy_net.bin", dir + L"addy_extra.bin", dir + L"addy_lm.bin", dir + L"addy_stat.bin");
    };
    DictionaryEngine d;
    Check(open(d) && d.HasStatModel(), "the dictionaries open");

    Line("== 1. the text before the sentence ==");
    {
        Is("alone:", Sentence(d, L"あついおちゃがのみたい"), L"熱いお茶が飲みたい");
        Is("after a sentence with 。:", Sentence(d, L"あついおちゃがのみたい", L"今日はとても寒い。"), L"熱いお茶が飲みたい");
        Is("after a sentence without 。:", Sentence(d, L"あしたはあめがふるらしい", L"会議の資料を送りました"), L"明日は雨が降るらしい");
        Is("after its own beginning:", Sentence(d, L"かいた", L"友達に手紙を"), L"書いた");
        Is("after its own beginning:", Sentence(d, L"かいた", L"夏休みに海の絵を"), L"描いた");
    }

    Line("== 2. digits ==");
    {
        struct { const wchar_t *in, *want; } const rows[] = {
            {L"3じにえきのまえであう", L"3時に駅の前で会う"}, {L"10じはんにおわる", L"10時半に終わる"}, {L"2かいめのもうしこみ", L"2回目の申し込み"}, {L"3がいのかいぎしつ", L"3階の会議室"},
            {L"4がつからしゃかいじん", L"4月から社会人"}, {L"さらを3まいあらう", L"皿を3枚洗う"}, {L"12がつ25にちによやくする", L"12月25日に予約する"}, {L"1じかんいじょうまった", L"1時間以上待った"},
            {L"5にんでたべる", L"5人で食べる"}, {L"1000えんではらう", L"1000円で払う"}};
        for (const auto& r : rows) Is(U(r.in), Sentence(d, r.in), r.want);
    }

    Line("== 3. English words typed with the Shift key ==");
    {
        struct { const wchar_t *in, *want; } const rows[] = {
            {L"Exceldehyouwotsukuru", L"Excelで表を作る"}, {L"LINEdehenjisuru", L"LINEで返事する"}, {L"iPhone15wokatta", L"iPhone15を買った"}, {L"Windows11ninaosu", L"Windows11に直す"},
            {L"A4noyoushinoinsatsu", L"A4の用紙の印刷"}, {L"SwitchwoTVnitsunagu", L"SwitchをTVにつなぐ"}, {L"YouTubewo1jikanmita", L"YouTubeを1時間見た"}, {L"asanoZoomniokureta", L"朝のZoomに遅れた"},
            {L"kyouhaTeamsdekaigi", L"今日はTeamsで会議"}, {L"Aguminosensei", L"A組の先生"}};
        for (const auto& r : rows) Is(U(r.in), Mixed(d, r.in), r.want);
        for (const auto* raw : { L"Kyouhasamui", L"Ashitahahareru", L"Todoitahakowoaketa", L"Hashittakyoriwokirokusuru", L"Tanakasanniau", L"kyouhasamui", L"arigatou" }) { // a slip of the Shift key, or no capital at all: Japanese
            std::wstring a, b;
            const bool mixed = d.TryMixedSentenceConvert(raw, false, a, b, false);
            bool latin = false;
            for (const wchar_t c : a) latin |= c < 0x80;
            Check((!mixed || !latin) && !d.IsLikelyEnglish(raw), U(raw) + " is Japanese", U(a));
        }
        for (const auto* raw : { L"Toyota", L"Yokohama", L"Ramen", L"Matsumotokiyoshi", L"Excel" }) { // a single word: as it was typed
            std::wstring a, b;
            Check(!d.TryMixedSentenceConvert(raw, false, a, b, false) && d.IsLikelyEnglish(raw), U(raw) + " stays as it was typed", U(a));
        }
    }

    Line("== 4. a clause cut anew ==");
    {
        struct { const wchar_t *clause, *prev, *want; } const rows[] = {
            {L"ふくをあらう", L"天気がいいので", L"服を洗う"}, {L"かいぎのしりょうを", L"明日の", L"会議の資料を"}, {L"いえにかえって", L"早く", L"家に帰って"}, {L"3じにえきで", L"明日の", L"3時に駅で"}};
        for (const auto& r : rows) {
            const auto c = d.ConvertClause(r.clause, r.clause, false, false, 9, true, false, true, true, r.prev, r.prev);
            Is(U(r.prev) + "|" + U(r.clause), c.empty() ? L"" : c[0].text, r.want);
        }
        // ... and the sentence around it is still known afterwards
        const std::wstring s = L"あしたのかいぎのしりょうをつくる";
        const auto clauses = d.SegmentIntoClauses(s, false);
        std::wstring before, after;
        for (size_t i = 0; i < clauses.size(); ++i) { const auto& c = clauses[i]; const auto v = d.Convert(c, c, false, false, 9, true, false, true, true, before, i); before = v[0].text; }
        d.ConvertClause(L"あしたのかいぎ", L"あしたのかいぎ", false, false, 9, true, false, true, true, L"", L"");
        for (size_t i = 0; i < clauses.size(); ++i) { const auto& c = clauses[i]; const auto v = d.Convert(c, c, false, false, 9, true, false, true, true, after, i); after = v[0].text; }
        Is("the sentence stays as it was:", after, before);
    }

    Line("== 5. the candidate list ==");
    {
        struct { const wchar_t *reading, *want; size_t place; } const rows[] = {
            {L"いとうさんは", L"伊藤さんは", 1}, {L"いとうさんは", L"伊東さんは", 3}, {L"かみを", L"髪を", 4}, {L"かみを", L"紙を", 5}, {L"にじかん", L"2時間", 3}, {L"かいて", L"書いて", 3}, {L"かいて", L"描いて", 4},
            {L"さいとうさん", L"斉藤さん", 4}, {L"さいとうさん", L"齋藤さん", 9}, {L"あつい", L"暑い", 3}, {L"あつい", L"熱い", 3}, {L"あつい", L"厚い", 4}};
        for (const auto& r : rows) { const auto c = One(d, r.reading); const size_t p = Place(c, r.want); Check(p && p <= r.place, U(r.reading) + ": " + U(r.want) + " among the first " + std::to_string(r.place), List(c)); }
        for (const auto* r : { L"いとうさんは", L"かいぎの", L"あした", L"ありがとうございます", L"とうきょう", L"せんたくする", L"きれいな", L"みつもりしょを" }) {
            const auto c = One(d, r);
            bool twice = false, plain = false, kata = false;
            for (size_t i = 0; i < c.size(); ++i) { plain |= c[i].text == r; kata |= c[i].text == RomajiConverter::HiraganaToKatakana(r); for (size_t j = 0; j < i; ++j) twice |= c[i].text == c[j].text; }
            Check(!twice && plain && kata && c.size() >= 3, U(r) + ": no entry twice, Hiragana and Katakana are there", List(c, 30));
        }
        for (const auto* r : { L"ごかくに", L"ごけんと", L"ごそうだ", L"ごりょう", L"ごへんし" }) { // typed half: what was typed, not a phrase that may follow
            const auto c = One(d, r);
            Check(!c.empty() && c[0].annotation.compare(0, 2, L"予測") != 0, U(r) + ": the first candidate is no prediction", List(c));
        }
    }

    Line("== 6. personal learning ==");
    {
        Is("before:", Sentence(d, L"いとうさんとはなす", L"", true), L"伊藤さんと話す");
        Check(!d.RecordLearning(L"いとうさんは", L"伊藤さんは", L"", L"") && !d.RecordLearning(L"いとうさんは", L"伊藤さんは", L"昨日", L"伊藤さんは"), "what was accepted as shown is not learned");
        Check(!Exists(L"learning.tsv") && !Exists(L"bigram_learning.tsv"), "... and nothing is written");
        Check(d.RecordLearning(L"いとうさんは", L"伊東さんは", L"", L"伊藤さんは"), "another candidate is learned");
        Is("the name in other sentences:", Sentence(d, L"いとうさんとはなす", L"", true), L"伊東さんと話す");
        Is("... and in others:", Sentence(d, L"きのういとうさんにあった", L"", true), L"昨日伊東さんに会った");
        Is("... not with learning switched off:", Sentence(d, L"いとうさんとはなす"), L"伊藤さんと話す");
        {
            DictionaryEngine e; // another program, or after a restart
            open(e);
            e.EnsureLoaded();
            Is("... also after a restart:", Sentence(e, L"いとうさんとはなす", L"", true), L"伊東さんと話す");
        }
        d.UnlearnEntry(L"いとうさんは", L"伊東さんは", L"");
        Is("taken back (Ctrl+BS):", Sentence(d, L"いとうさんとはなす", L"", true), L"伊藤さんと話す");

        Check(d.RecordLearning(L"こどもが", L"子供が", L"", L"子どもが"), "another spelling of the same word is learned");
        Is("子供 everywhere:", Sentence(d, L"こどものころのしゃしん", L"", true), L"子供の頃の写真");
        d.UnlearnEntry(L"こどもが", L"子供が", L"");

        Check(d.RecordLearning(L"あつい", L"熱い", L"", L"暑い"), "a word that only sounds alike is learned for its clause ...");
        Is("... but not against the words around:", Sentence(d, L"きょうはあさからほんとうにあつい", L"", true), L"今日は朝から本当に暑い");
        Is("... alone it comes first:", One(d, L"あつい", true)[0].text, L"熱い");
        d.UnlearnEntry(L"あつい", L"熱い", L"");
        Is("... until it is taken back:", One(d, L"あつい", true)[0].text, One(d, L"あつい")[0].text);

        // what older versions wrote: text accepted as shown, right or wrong
        const std::string now = std::to_string((long long)std::time(nullptr));
        WriteFileUtf8(L"learning.tsv", "かいぎの\t懐疑の\t9\t" + now + "\nあついおちゃ\t暑いお茶\t4\t" + now + "\nきょうは\t京は\t3\t" + now + "\n");
        WriteFileUtf8(L"bigram_learning.tsv", "明日の\tかいぎの\t懐疑の\n今日は\tあめ\t飴\n");
        DictionaryEngine old;
        open(old);
        old.EnsureLoaded();
        Is("learning files of older versions do no harm:", Sentence(old, L"あしたのかいぎのしりょうをおくる", L"", true), L"明日の会議の資料を送る");
        Is("...", Sentence(old, L"きょうはあめがふる", L"", true), L"今日は雨が降る");
        Is("...", Sentence(old, L"あついおちゃをのむ", L"", true), L"熱いお茶を飲む");
        Wipe();
    }

    Line("== 7. a registered word goes first ==");
    {
        WriteFileUtf8(L"user_dict.tsv", "あでぃ\tAddy IME\t名詞\t\t\n");
        DictionaryEngine e;
        open(e);
        e.EnsureLoaded();
        Is("", Sentence(e, L"あでぃをつかう", L"", true), L"Addy IMEを使う");
        const auto c = One(e, L"あでぃ", true);
        Check(!c.empty() && c[0].text == L"Addy IME" && c[0].isUserWord, "alone: Addy IME", List(c));
        Wipe();
    }

    Line("== 8. typed key by key ==");
    {
        // (v1.2.9 stopped at ごけんと: the engine process ended)
        static const wchar_t* const kText[] = {
            L"おみつもりしょをおおくりしますので、ごけんとうください", L"まえむきにごけんとういただけますとさいわいです", L"ごかくにんよろしくおねがいします", L"きのうは10じはんにかえって、すぐねました",
            L"らいしゅうのもくようび15じからかいぎしつをよやくしました！", L"こんどいっしょにごはんたべにいこうよ、えきまえのらーめんやさんとか", L"ちょっとまってください。いまからそちらへむかいます。", L"それな！まじでむずかしすぎてわらった"};
        size_t keys = 0, bad = 0;
        std::string first;
        for (const auto* t : kText) for (size_t n = 1; n <= wcslen(t); ++n) {
            const std::wstring r(t, n);
            ++keys;
            try {
                if (Sentence(d, r).empty() || One(d, r.substr(r.size() > 6 ? r.size() - 6 : 0)).empty()) { ++bad; if (first.empty()) first = U(r) + " (empty)"; }
            } catch (const std::exception& e) { ++bad; if (first.empty()) first = U(r) + " " + e.what(); d.leftText.clear(); }
        }
        for (const auto* raw : { L"Excelnohyouwo3maiinsatsushite,Teamsdeokutta!", L"iPhone15Prodeshashinwotoru", L"PowerPointnosuraidowonaosu", L"A4no5G,3D(X)&Y-Z/100%" })
            for (size_t n = 1; n <= wcslen(raw); ++n) {
                std::wstring a, b;
                ++keys;
                try { d.TryMixedSentenceConvert(std::wstring(raw, n), false, a, b, false); d.IsLikelyEnglish(std::wstring(raw, n)); }
                catch (const std::exception& e) { ++bad; if (first.empty()) first = U(std::wstring(raw, n)) + " " + e.what(); }
            }
        Check(bad == 0, "every beginning of " + std::to_string(keys) + " texts is converted", first);
    }

    Line("== 9. verbs and adjectives, alone and in short sentences ==");
    {
        // the usage table counts letters: typed alone it must not turn a verb into other words or into Kana
        for (const auto& r : { std::pair<const wchar_t*, const wchar_t*>{L"しにたい", L"死にたい"}, {L"しんで", L"死んで"}, {L"しななければよかった", L"死ななければよかった"}, {L"わたしそう", L"渡しそう"}, {L"わたしおわった", L"渡し終わった"},
                               {L"たのみかた", L"頼み方"}, {L"ねかた", L"寝方"}, {L"みなくてもいい", L"見なくてもいい"}, {L"うらなくてもいい", L"売らなくてもいい"}, {L"きはじめた", L"着始めた"}, {L"おとそう", L"落とそう"}, {L"ひろうと", L"拾うと"},
                               {L"よぼうかな", L"呼ぼうかな"}, {L"やります", L"やります"}, {L"さくや", L"昨夜"}, {L"きょうですか", L"今日ですか"}, {L"さむいし", L"寒いし"}, {L"こまかかった", L"細かかった"},
                               {L"びょうきでしなずにすんだ", L"病気で死なずに済んだ"}, {L"こどもをおこしかた", L"子供を起こし方"}, {L"なまえをしりにいく", L"名前を知りに行く"}, {L"じがこまかくなる", L"字が細かくなる"}, {L"じがこまかくないとみづらい", L"字が細かくないと見づらい"},
                               {L"へやがあたたかくなる", L"部屋が暖かくなる"}, {L"てがみをかく", L"手紙を書く"}, {L"きれいなじをかく", L"きれいな字を書く"} })
            Is("", Sentence(d, r.first), r.second);
        for (const auto& r : { std::pair<const wchar_t*, const wchar_t*>{L"たいいんしてからはじめてそとにでた", L"退院してから初めて外に出た"}, {L"ひっこしてからはじめてのふゆ", L"引っ越してから初めての冬"}, {L"はなしをきいてはじめてしった", L"話を聞いて初めて知った"},
                               {L"らいしゅうからはじめてください", L"来週から始めてください"}, {L"じゅんびしてからはじめてください", L"準備してから始めてください"}, {L"はじめてからさんねんになる", L"始めてから三年になる"},
                               {L"いっしょうにはいでおわった", L"一勝二敗で終わった"}, {L"さんしょうにはい", L"三勝二敗"}, {L"いっしょうわすれない", L"一生忘れない"} })
            Is("", Sentence(d, r.first), r.second);
        // nouns that sound like a verb form stay nouns, alone and after a committed clause
        for (const auto& r : { std::pair<const wchar_t*, const wchar_t*>{L"こえで", L"声で"}, {L"なりて", L"なり手"}, {L"うりて", L"売り手"}, {L"きってが", L"切手が"}, {L"しょうじの", L"障子の"}, {L"しょうじが", L"障子が"},
                               {L"とりつけこうじの", L"取り付け工事の"}, {L"こまかいあわが", L"細かい泡が"}, {L"わたしの", L"私の"}, {L"うみに", L"海に"}, {L"たかた", L"高田"}, {L"しろいし", L"白石"}, {L"いわせ", L"岩瀬"}, {L"おうじやく", L"王子役"} })
            Is("", Sentence(d, r.first), r.second);
        Is("after 誠に:", Sentence(d, L"かってながら", L"誠に"), L"勝手ながら");
        Is("after 過去:", Sentence(d, L"さいたと", L"過去"), L"最多と");
        Is("after 封筒に:", Sentence(d, L"きっては", L"封筒に"), L"切手は");
    }

    Line("== 10. v1.2.11: readings that are often typed wrong, the words before the caret ==");
    {
        // Misread.h: the word that is meant ...
        for (const auto& r : { std::pair<const wchar_t*, const wchar_t*>{L"おうきなこえでよぶ", L"大きな声で呼ぶ"}, {L"そうゆうことです", L"そういうことです"}, {L"いちようほうこくします", L"一応報告します"}, {L"あめがおうい", L"雨が多い"},
                               {L"おうどおりをあるく", L"大通りを歩く"}, {L"だれもきずかない", L"誰も気づかない"}, {L"おうかみがでる", L"狼が出る"},
        // ... and the words that really have that reading
                               {L"おういをつぐ", L"王位を継ぐ"}, {L"おうさまにあう", L"王様に会う"}, {L"おうきゅうてあてをする", L"応急手当をする"}, {L"おうじとおうじょ", L"王子と王女"}, {L"きずがいたい", L"傷が痛い"}, {L"とうようのれきし", L"東洋の歴史"} })
            Is("", Sentence(d, r.first), r.second);
        const auto after = [&](const std::wstring& text, const std::wstring& reading, const std::wstring& typed) {
            std::wstring out, prev = text;
            d.SetLeft(text, reading);
            size_t index = 0;
            for (const auto& s : d.SegmentIntoClauses(typed, false)) {
                const auto c = d.Convert(s, s, false, false, 9, true, false, true, true, prev, index++);
                prev = c.empty() ? s : c[0].text;
                out += prev;
            }
            d.ClearLeft();
            return out;
        };
        Is("after 新しい服を:", after(L"新しい\x1F服を", L"あたらしい\x1Fふくを", L"きる"), L"着る");
        Is("after 野菜を:", after(L"包丁で\x1F野菜を", L"ほうちょうで\x1Fやさいを", L"きる"), L"切る");
        Is("after 友達に手紙を:", after(L"友達に\x1F手紙を", L"ともだちに\x1Fてがみを", L"かいた"), L"書いた");
        Is("after 海の絵を:", after(L"海の\x1F絵を", L"うみの\x1Fえを", L"かいた"), L"描いた");
        // the words are known only when every piece is a rendering of its reading; a text without readings still counts as text
        d.SetLeft(L"新しい\x1F服を", L"あたらしい\x1Fふくを");
        const bool known = d.LeftWords() != nullptr && d.leftPieces.size() == 2 && d.leftText == L"新しい服を" && d.leftWhole;
        d.SetLeft(L"新しい\x1F服を", L"あたらしい\x1Fぼうしを");
        const bool other = d.LeftWords() == nullptr && d.leftText == L"新しい服を";
        d.SetLeft(L"新しい服を", L"");
        const bool none = d.LeftWords() == nullptr && d.leftPieces.empty() && d.leftText == L"新しい服を";
        Check(known && other && none, "the words before the caret are known only with their readings", std::string(known ? "" : "with the readings; ") + (other ? "" : "another reading; ") + (none ? "" : "no reading"));
        d.SetLeft(L"今日は休みだ。\x1F服を", L"きょうはやすみだ。\x1Fふくを");
        const bool ended = d.leftText == L"服を" && d.leftPieces.size() == 1;
        std::wstring longText, longRead;
        for (int k = 0; k < 30; ++k) { longText += (k ? L"\x1F" : L"") + std::wstring(L"新しい"); longRead += (k ? L"\x1F" : L"") + std::wstring(L"あたらしい"); }
        d.SetLeft(longText, longRead);
        const bool cutOff = d.leftPieces.size() < 30 && d.leftPieces.size() >= 10 && !d.leftWhole;
        d.ClearLeft();
        Check(ended && cutOff && d.leftText.empty() && d.leftPieces.empty() && d.leftWhole, "what stands before the end of a sentence does not count, a long text is cut off", std::string(ended ? "" : "end of a sentence; ") + (cutOff ? "" : std::to_string(d.leftPieces.size()) + " pieces"));
        // a clause by itself, after a text with readings (EngineServer.cpp, OP_CONVERT)
        const auto wear = d.ConvertClause(L"きた", L"きた", false, false, 9, true, false, true, true, L"上着を", L"寒いから\x1F上着を", L"さむいから\x1Fうわぎを");
        const auto came = d.ConvertClause(L"きた", L"きた", false, false, 9, true, false, true, true, L"友達が", L"駅まで\x1F友達が", L"えきまで\x1Fともだちが");
        Check(!wear.empty() && !came.empty() && wear[0].text == L"着た" && came[0].text == L"来た" && d.leftText.empty(), "one clause after 上着を / 友達が", List(wear, 3) + " | " + List(came, 3));
        // words of Addy's own lists of net words
        Check(d.OfNetLists(L"ひかきん", L"ヒカキン") && !d.OfNetLists(L"てがみ", L"手紙") && d.OfNetLists(L"ぐーぐる", L"Google"), "net words are known as such");
        // など stays in kana (spell1211)
        for (const auto& r : { std::pair<const wchar_t*, const wchar_t*>{L"にほんなど", L"日本など"}, {L"じかんなど", L"時間など"}, {L"おおさかなど", L"大阪など"} })
            Is("", Sentence(d, r.first), r.second);
        // known to be worse than in v1.2.10 (the fitted weights are better on the whole)
        for (const auto& r : { std::pair<const wchar_t*, const wchar_t*>{L"ふといね", L"太いね"}, {L"きょねんからはじめてつづけている", L"去年から始めて続けている"} }) Line("INFO  known: " + U(r.second) + " <- " + U(Sentence(d, r.first)));
    }

    Line("== v1.3.4. optional context model ==");
    {
        using Context = AddyContextModel;
        Context model;
        const auto shipped = dir + L"addy_ctx.bin";
        const auto scratch = g_data + L"\\AddyIME\\test_model.bin";
        const auto score = [&](const std::wstring& a, const std::wstring& b) {
            Context::Sentence state(model, a);
            return state.Difference(b);
        };
        Check(!model.Open(scratch) && !model.IsOpen(), "no file means no context model");
        Check(score(L"銀行の講座", L"銀行の口座") == 0.f, "no contribution without a model");
        Check(model.Open(shipped), "the shipped model opens");
        const auto a = score(L"銀行の講座から引き出した", L"銀行の口座から引き出した");
        const auto b = score(L"銀行の口座から引き出した", L"銀行の講座から引き出した");
        Check(a > 0.f && std::abs(a + b) < .0001f, "both directions agree for a bank account");
        Check(score(L"英語の口座を受ける", L"英語の講座を受ける") > 0.f, "opposite spelling in a classroom");
        Check(score(L"週末の火事を分担する", L"週末の家事を分担する") > 0.f, "housework");
        Check(score(L"口座", L"講座") == 0.f && score(L"週末の家事", L"週末の家事") == 0.f, "no context or no change");
        Check(score(L"週末の家事", L"週末の") == 0.f && score(L"週末の家事", L"週末のAB") == 0.f, "deletions and unseen pairs");
        Check(score(std::wstring(100, L'あ') + L"口座", std::wstring(100, L'あ') + L"講座") == 0.f, "long input bypass");
        // The cache is shared across proposed paths from one sentence.
        // Scores must match a new workspace even after a common prefix
        // shrinks, becomes longer again, or changes spelling.
        {
            Context::Workspace shared;
            bool match = true;
            for (const auto& text : {L"銀行の", L"英語の", L"銀行の定期", L"銀行の", L"母の", L"英語の"}) {
                const std::wstring x = std::wstring(text) + L"口座を調べる";
                const std::wstring y = std::wstring(text) + L"講座を調べる";
                Context::Sentence state(model, x, shared);
                match &= std::abs(state.Difference(y) - score(x, y)) < .0001f;
            }
            Check(match, "using cached states gives identical scores");
        }
        WriteFileUtf8(L"test_model.bin", "ADCT");
        Check(!model.Open(scratch) && !model.IsOpen(), "a short file disables the model");
        {
            std::ifstream in(shipped.c_str(), std::ios::binary);
            std::string bytes((std::istreambuf_iterator<char>(in)), {});
            if (bytes.size() > 64) bytes.back() ^= 1;
            WriteFileUtf8(L"test_model.bin", bytes);
            Check(bytes.size() > 64 && !model.Open(scratch), "a damaged payload fails its checksum");
            if (bytes.size() > 64) { bytes.back() ^= 1; bytes[8] ^= 1; }
            WriteFileUtf8(L"test_model.bin", bytes);
            Check(bytes.size() > 64 && !model.Open(scratch), "invalid dimensions are rejected");
        }
        Check(model.Open(shipped), "a good model still opens after a failed reload");
        DeleteFileW(scratch.c_str());
    }

    Line("== v1.3.4. homophones, repeated readings and names ==");
    {
        DictionaryEngine e;
        open(e);
        for (const auto& r : {
            std::pair<const wchar_t*, const wchar_t*>{L"あめがふってあめがとけた", L"雨が降って飴が溶けた"},
            {L"ふるいはしをわたってはしをかった", L"古い橋を渡って箸を買った"},
            {L"かいしゃのきかいをなおすきかいをえた", L"会社の機械を直す機会を得た"},
            {L"ぎんこうのこうざをひらいてえいごのこうざをうける", L"銀行の口座を開いて英語の講座を受ける"},
            {L"かみをとかしてからかみをおった", L"髪をとかしてから紙を折った"},
            {L"すすむさんがきた", L"進さんが来た"},
            {L"まなぶくんとあそぶ", L"学くんと遊ぶ"},
            {L"にんずうをけいさんする", L"人数を計算する"},
            {L"おかあさんにでんわをかけた", L"お母さんに電話をかけた"},
            {L"みなさんのおかげです", L"皆さんのおかげです"},
            {L"ふじさんがみえる", L"富士山が見える"},
            {L"いしかわけんさん", L"石川県産"},
            {L"ゆうきあおいさん", L"悠木碧さん"},
            {L"しんにゅうしゃいんにしゃしょうをおくるしきがあった", L"新入社員に社章を贈る式があった"}
        }) Is("Space", Sentence(e, r.first), r.second);
        Sentence(e, L"あめがふってあめがとけた");
        const auto first = e.ConvertClause(L"あめが", L"あめが", false, false, 9, true, false, true, true, L"");
        const auto second = e.ConvertClause(L"あめが", L"あめが", false, false, 9, true, false, true, true,
                                            L"降って", L"雨が\x1f降って", L"あめが\x1fふって");
        Check(Place(first, L"雨が") == 1 && Place(second, L"飴が") == 1,
              "revisiting a repeated clause", List(first, 2) + " | " + List(second, 2));
        const auto c = One(e, L"さきさんは");
        Check(Place(c, L"早紀さんは") && Place(c, L"咲希さんは"), "multiple given names stay available", List(c));
        e.AdjustCandidatePref(L"さきさんは", L"咲希さんは", 1);
        Is("a pin beats the list", One(e, L"さきさんは")[0].text, L"咲希さんは");
        e.AdjustCandidatePref(L"さきさんは", L"早紀さんは", -2);
        Check(Place(One(e, L"さきさんは"), L"早紀さんは") == 0, "a hidden candidate stays hidden");
        e.AdjustCandidatePref(L"さきさんは", L"", 0);
        Check(e.RecordLearning(L"さきさんは", L"咲希さんは", L"", L"早紀さんは"), "a different given name can be learned");
        Is("the learned spelling wins", Sentence(e, L"さきさんは", L"", true), L"咲希さんは");
        Is("learning can be switched off", Sentence(e, L"さきさんは", L"", false), L"早紀さんは");
        Check(e.RecordLearning(L"まなぶくん", L"学君", L"", L"学くん"), "learn a joined name");
        Is("joined name with learning", Sentence(e, L"まなぶくん", L"", true), L"学君");
        Is("joined name without learning", Sentence(e, L"まなぶくん", L"", false), L"学くん");
        e.UnlearnEntry(L"まなぶくん", L"学君", L"");
        e.AdjustCandidatePref(L"まなぶくん", L"学君", 1);
        Is("keep a pin when joining names", Sentence(e, L"まなぶくん", L"", false), L"学君");
        e.AdjustCandidatePref(L"さとうちゃん", L"砂糖ちゃん", 1);
        Is("pin for a recut surname with chan", Sentence(e, L"さとうちゃん", L"", false), L"砂糖ちゃん");
        {
            DictionaryEngine restart;
            open(restart);
            restart.EnsureLoaded();
            Is("recut pin survives engine restart", Sentence(restart, L"さとうちゃん", L"", false), L"砂糖ちゃん");
        }
        e.AdjustCandidatePref(L"さとうちゃん", L"", 0);
        e.AdjustCandidatePref(L"さとうちゃん", L"佐藤ちゃん", -2);
        Check(Sentence(e, L"さとうちゃん", L"", false) != L"佐藤ちゃん", "hide a recut surname with chan");
        {
            DictionaryEngine restart;
            open(restart);
            restart.EnsureLoaded();
            Check(Sentence(restart, L"さとうちゃん", L"", false) != L"佐藤ちゃん", "hidden recut spelling survives engine restart");
        }
        Check(e.RecordLearning(L"しのぶくん", L"信夫君", L"", L"忍くん"), "remember another given name");
        Is("a learned spelling is kept even if already first", Sentence(e, L"しのぶくん", L"", true), L"信夫君");
        Is("another name with learning off", Sentence(e, L"しのぶくん", L"", false), L"忍くん");
        Wipe();
        WriteFileUtf8(L"user_dict.tsv", "すすむさん\t歩夢さん\t名詞\t\t\n");
        DictionaryEngine user;
        open(user);
        user.EnsureLoaded();
        Is("a registered reading wins", One(user, L"すすむさん", true)[0].text, L"歩夢さん");
        Wipe();
    }

    Line("== v1.3.4. spoken initialisms ==");
    {
        DictionaryEngine e;
        open(e);
        for (const auto& r : {
            std::pair<const wchar_t*, const wchar_t*>{L"ぴーてぃーえーのかいぎ", L"PTAの会議"},
            {L"しーえすぶいふぁいる", L"CSVファイル"},
            {L"えーてぃーえむでおかねをおろす", L"ATMでお金を下ろす"},
            {L"でぃーぶいでぃーをみる", L"DVDを見る"},
            {L"えいあい", L"AI"}, {L"じぇいあーるのえき", L"JRの駅"},
            {L"えーるをおくる", L"エールを送る"}, {L"けいえいあいであ", L"経営アイデア"},
            {L"あいすくりーむ", L"アイスクリーム"}, {L"まいてぃー", L"マイティー"},
            {L"れんあい", L"恋愛"}, {L"しーふーど", L"シーフード"}
        }) Is("Space", Sentence(e, r.first), r.second);
        const std::wstring r = L"ぴーてぃーえー", kata = L"ピーティーエー";
        const auto choices = One(e, r);
        Check(Place(choices, L"PTA") == 1 && Place(choices, kata) > 1, "the spoken form stays in the list", List(choices));
        e.AdjustCandidatePref(r, kata, 1);
        Check(Place(One(e, r), kata) == 1, "a pin beats an initialism");
        e.AdjustCandidatePref(r, L"", 0);
        Check(e.RecordLearning(r, kata, L"", L"PTA") && Place(One(e, r, true), kata) == 1, "a learned alternative wins");
        Check(Place(One(e, r, false), L"PTA") == 1, "the learned initialism spelling can be disabled");
        e.AdjustCandidatePref(r, L"PTA", 1);
        Check(Place(One(e, r, true), L"PTA") == 1, "the acronym can be pinned above a learned reading");
        e.AdjustCandidatePref(r, L"PTA", -2);
        Check(!Place(One(e, r, true), L"PTA"), "a hidden acronym is not offered again");
        const std::wstring file = L"しーえすぶいふぁいる", csv = L"CSVファイル";
        auto both = One(e, file);
        Check(Place(both, csv) == 1 && both.size() > 1, "a compound after a recut", List(both));
        e.AdjustCandidatePref(file, csv, -2);
        Check(!Place(One(e, file), csv), "a recut cannot reintroduce a hidden candidate");
        e.AdjustCandidatePref(file, csv, -1);
        Check(Place(One(e, file), csv) != 1, "a recut cannot promote a demoted candidate");
        if (both.size() > 1) {
            e.AdjustCandidatePref(file, both[1].text, 1);
            Check(Place(One(e, file), both[1].text) == 1, "the recut keeps a pinned alternative");
        }
        Wipe();
        WriteFileUtf8(L"user_dict.tsv", "ぴーてぃーえー\tＰＴＡ\t名詞\t\t\n");
        DictionaryEngine user;
        open(user);
        user.EnsureLoaded();
        Check(Place(One(user, r, true), L"ＰＴＡ") == 1, "a user entry beats an initialism");
        Wipe();
    }

    Line("");
    Line("== v1.3.5 short expressions and personal choices ==");
    {
        Wipe();
        AddyShortPhrase table;
        const auto shipped = dir + L"addy_short.bin", scratch = g_data + L"\\AddyIME\\test_short.bin";
        Check(!table.Open(scratch) && !table.IsOpen(), "missing optional phrase table");
        WriteFileUtf8(L"test_short.bin", "ADSP");
        Check(!table.Open(scratch), "truncated phrase header");
        std::ifstream in(shipped.c_str(), std::ios::binary);
        std::string data((std::istreambuf_iterator<char>(in)), {});
        if (data.size() > 24) data.back() ^= 1;
        WriteFileUtf8(L"test_short.bin", data);
        Check(data.size() > 24 && !table.Open(scratch), "phrase payload CRC");
        DeleteFileW(scratch.c_str());
        Check(table.Open(shipped), "valid table loads after a failure");
        Is("exact reading with punctuation", table.Find(L"もうでる！？", 31, 3, 6).text, L"もう出る！？");
        Check(table.Find(L"えんかく", 31, 3, 6).text.empty(), "do not overwrite a standalone compound");
        Check(table.Find(L"もうでるとはかぎらない", 31, 3, 6).text.empty(), "no prefix of a longer sentence");
        Check(table.Find(L"もうでる", 0, 3, 6).text.empty(), "short expressions switch");
        DictionaryEngine e;
        open(e);
        for (const auto& test : {
            std::pair<const wchar_t*, const wchar_t*>{L"もうでる", L"もう出る"},
            {L"いつきた", L"いつ来た"}, {L"がっこうついた", L"学校着いた"},
            {L"しごとはいった", L"仕事入った"}, {L"はしとった", L"箸取った"},
            {L"いまいきますね", L"今行きますね"}, {L"うんそうだね", L"うんそうだね"},
            {L"きょうどうしよう", L"今日どうしよう"}, {L"えんかく", L"遠隔"},
            {L"ふつうになる", L"普通になる"}, {L"でんわがふつうだ", L"電話が不通だ"},
            {L"あめふってる？", L"雨降ってる？"}, {L"かってしまった", L"買ってしまった"}
        }) Is("short", Sentence(e, test.first), test.second);
        for (const std::wstring r : {L"しごとはいった", L"はしとった"}) {
            auto parts = e.SegmentIntoClauses(r, false);
            std::wstring prev;
            bool valid = !parts.empty();
            for (size_t i = 0; i < parts.size(); ++i) {
                auto list = e.Convert(parts[i], parts[i], false, false, 9, true, false, true, true, prev, i);
                valid &= !list.empty();
                if (list.empty()) break;
                prev = list[0].text;
                if (parts.size() > 1 && prev != parts[i]) valid &= !e.WordsOf1210(parts[i], prev).empty();
            }
            Check(valid, "preserve the reading at each clause boundary: " + U(r));
        }
        const std::wstring r = L"いつきた";
        auto list = One(e, r);
        Check(Place(list, L"いつ来た") == 1 && Place(list, L"五木田") > 1, "keep the original name as an alternative", List(list));
        e.AdjustCandidatePref(r, L"五木田", 1);
        Is("pinned name", Sentence(e, r), L"五木田");
        e.AdjustCandidatePref(r, L"いつ来た", -2);
        Check(!Place(One(e, r), L"いつ来た"), "respect a hidden short candidate");
        e.AdjustCandidatePref(r, L"", 0);
        Check(e.RecordLearning(r, L"五木田", L"", L"いつ来た"), "record a name over a phrase");
        Is("learned name", Sentence(e, r, L"", true), L"五木田");
        Is("learning off", Sentence(e, r, L"", false), L"いつ来た");
        Wipe();
        WriteFileUtf8(L"user_dict.tsv", "いつきた\t伊月田\t名詞\t\t\n");
        DictionaryEngine user;
        open(user);
        user.EnsureLoaded();
        Is("registered name over a short expression", Sentence(user, r, L"", true), L"伊月田");
        Wipe();
    }
    Line("");
    Line("== v1.3.6 inflections, spelling cues and personal choices ==");
    {
        Wipe();
        AddySpellingCues table;
        const auto shipped = dir + L"addy_cues.bin", scratch = g_data + L"\\AddyIME\\test_cues.bin";
        Check(!table.Open(scratch) && !table.IsOpen(), "missing optional spelling cues");
        WriteFileUtf8(L"test_cues.bin", "ADSC");
        Check(!table.Open(scratch) && !table.IsOpen(), "truncated spelling cue header");
        std::ifstream in(shipped.c_str(), std::ios::binary);
        std::string data((std::istreambuf_iterator<char>(in)), {});
        if (data.size() > 24) data.back() ^= 1;
        WriteFileUtf8(L"test_cues.bin", data);
        Check(data.size() > 24 && !table.Open(scratch) && !table.IsOpen(), "spelling cue payload CRC");
        DeleteFileW(scratch.c_str());
        Check(table.Open(shipped) && table.IsOpen(), "valid spelling cues load after a failure");
        AddySpellingCues::Match q, rev;
        const auto a = L"配電の現場で活線工法を学ぶ", b = L"拝殿の現場で活線工法を学ぶ";
        Check(table.Compare(a, b, q) && q.Compound() && q.Margin() < 0. && q.Content() >= 2,
              "support the electrical sense in a power distribution context");
        Check(table.Compare(b, a, rev) && rev.Margin() == -q.Margin(), "the two orderings give opposite scores");
        Check(!table.Compare(a, a, q) && q.first.empty(), "identical spellings have no margin");
        Check(!table.Compare(L"家事", L"火事", q), "no context on either side");
        Check(!table.Compare(L"", b, q), "missing first surface");
        Check(!table.Compare(std::wstring(97, L'あ'), b, q), "context length bound");
        table.Close();
        Check(!table.Compare(a, b, q) && !table.IsOpen(), "unavailable cues do not influence ranking");
        DictionaryEngine e;
        open(e);
        e.EnsureLoaded();
        for (const auto& test : {
            std::pair<const wchar_t*, const wchar_t*>{L"いえにおいで", L"家においで"},
            {L"いえにおいた", L"家に置いた"}, {L"いえにおいて", L"家に置いて"},
            {L"えきへいそいで！", L"駅へ急いで！"}, {L"うみでおよいだ", L"海で泳いだ"},
            {L"はみせて", L"歯見せて"}, {L"かぎない", L"鍵ない"}, {L"かみとかした", L"髪とかした"},
            {L"みせのまえいる", L"店の前いる"}, {L"はらいたくない", L"払いたくない"},
            {L"いいたくない", L"言いたくない"}, {L"むすこがにっこうにいった", L"息子が日光に行った"}
        }) Is("v136", Sentence(e, test.first), test.second);
        const std::wstring r = L"ひときた";
        auto candidates = One(e, r);
        Check(Place(candidates, L"人来た") == 1 && Place(candidates, L"人来田") > 1,
              "a geographical name is still selectable", List(candidates));
        e.AdjustCandidatePref(r, L"人来田", 1);
        Is("pinned geographical name", Sentence(e, r), L"人来田");
        e.AdjustCandidatePref(r, L"人来た", -2);
        Check(!Place(One(e, r), L"人来た"), "a hidden ellipsis stays hidden");
        e.AdjustCandidatePref(r, L"", 0);
        Check(e.RecordLearning(r, L"人来田", L"", L"人来た"), "learn geographical name");
        Is("learned geographical name", Sentence(e, r, L"", true), L"人来田");
        Is("learning disabled after name", Sentence(e, r, L"", false), L"人来た");
        Wipe();
    }
    {
        Wipe();
        const std::wstring r = L"おはしとる";
        DictionaryEngine e;
        open(e);
        e.EnsureLoaded();
        Is("joined short expression before learning", Sentence(e, r, L"", true), L"お箸取る");
        Check(e.RecordLearning(r, L"お箸とる", L"", L"お箸取る"), "choose another spelling of a joined expression");
        Is("joined expression learning off", Sentence(e, r, L"", false), L"お箸取る");
        Is("chosen spelling survives a different proposed split", Sentence(e, r, L"", true), L"お箸とる");
        DictionaryEngine reopened;
        open(reopened);
        reopened.EnsureLoaded();
        Is("joined choice persists on reopening", Sentence(reopened, r, L"", true), L"お箸とる");
        reopened.AdjustCandidatePref(r, L"お箸取る", 1);
        Is("an explicit pin takes priority over learning", Sentence(reopened, r, L"", true), L"お箸取る");
        reopened.AdjustCandidatePref(r, L"", 0);
        reopened.UnlearnEntry(r, L"お箸とる");
        Is("undo a joined choice", Sentence(reopened, r, L"", true), L"お箸取る");
        Wipe();
    }
    Line("SUMMARY: " + std::to_string(g_pass) + " passed, " + std::to_string(g_fail) + " failed");
    printf("typing_unit: %d passed, %d failed\n", g_pass, g_fail);
    return g_fail ? 1 : 0;
}
