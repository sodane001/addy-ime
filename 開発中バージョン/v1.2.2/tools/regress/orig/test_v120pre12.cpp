#include <windows.h>
#include <io.h>
#include <fcntl.h>
#include <chrono>
#include <iostream>
#include <string>
#include <vector>
#include "Dictionary.h"

int wmain() {
    _setmode(_fileno(stdout), _O_U8TEXT);
    DictionaryEngine eng;
    auto t0 = std::chrono::high_resolution_clock::now();
    bool ok = eng.OpenMappedDictsFromPaths(
        L"d:\\自作ソフト\\Addy IME\\開発中バージョン\\v1.2.0-pre.12\\dict\\addy_dict.bin",
        L"d:\\自作ソフト\\Addy IME\\開発中バージョン\\v1.2.0-pre.12\\dict\\addy_en.bin",
        L"d:\\自作ソフト\\Addy IME\\開発中バージョン\\v1.2.0-pre.12\\dict\\addy_net.bin",
        L"d:\\自作ソフト\\Addy IME\\開発中バージョン\\v1.2.0-pre.12\\dict\\addy_extra.bin",
        L"d:\\自作ソフト\\Addy IME\\開発中バージョン\\v1.2.0-pre.12\\dict\\addy_lm.bin"
    );
    auto t1 = std::chrono::high_resolution_clock::now();
    double openMs = std::chrono::duration<double, std::milli>(t1 - t0).count();
    std::wcout << L"Open5Files: " << (ok ? L"OK" : L"FAIL")
               << L" openMs=" << openMs
               << L" totalDict=" << eng.GetTotalBuiltInWordCount()
               << L" lmEntries=" << eng.GetLmEntryCount() << L"\n";
    if (!ok || eng.GetLmEntryCount() < 25000) return 1;

    struct Case {
        const wchar_t* category;
        const wchar_t* reading;
        const wchar_t* rawAscii;
        const wchar_t* prevCtx;
        const wchar_t* expected;
        bool anyCandidate;
    };

    std::vector<Case> cases = {
        // 1. Pre-Trained Statistical LM Cross-Context Bigrams (12)
        { L"LM-Bi", L"かいさい", L"kaisai", L"会議を", L"開催", false },
        { L"LM-Bi", L"きょうゆう", L"kyouyuu", L"資料を", L"共有", false },
        { L"LM-Bi", L"しゅうせい", L"syuusei", L"バグを", L"修正", false },
        { L"LM-Bi", L"まーじ", L"ma-ji", L"プルリクを", L"マージ", false },
        { L"LM-Bi", L"きれる", L"kireru", L"充電が", L"切れる", false },
        { L"LM-Bi", L"おります", L"orimasu", L"お世話になって", L"おります", false },
        { L"LM-Bi", L"よろしく", L"yorosiku", L"ご確認", L"よろしく", false },
        { L"LM-Bi", L"けんさく", L"kensaku", L"スマホで", L"検索", false },
        { L"LM-Bi", L"そうだん", L"soudan", L"友達と", L"相談", false },
        { L"LM-Bi", L"じっこう", L"jikkou", L"テストを", L"実行", false },
        { L"LM-Bi", L"ほぞん", L"hozon", L"ファイルを", L"保存", false },
        { L"LM-Bi", L"ていしゅつ", L"teisyutu", L"資料を", L"提出", false },

        // 2. 8-State POS Viterbi + Pre-Trained LM Whole Sentences (16)
        { L"LM-Vit", L"かいぎをかいさいする", L"kaigiwokaisaisuru", L"", L"会議を開催する", false },
        { L"LM-Vit", L"しりょうをきょうゆうします", L"siryouwokyouyuusimasu", L"", L"資料を共有します", false },
        { L"LM-Vit", L"ばぐをしゅうせいしました", L"baguwosyuuseisimasita", L"", L"バグを修正しました", false },
        { L"LM-Vit", L"じゅうでんがきれた", L"juudengakireta", L"", L"充電が切れた", false },
        { L"LM-Vit", L"ぷるりくをまーじした", L"pururikuwoma-jisita", L"", L"プルリクをマージした", false },
        { L"LM-Vit", L"すまほでけんさくする", L"sumahodekensakusuru", L"", L"スマホで検索する", false },
        { L"LM-Vit", L"ともだちとそうだんする", L"tomodatitosoudansuru", L"", L"友達と相談する", false },
        { L"LM-Vit", L"てすとをじっこうする", L"tesutowojikkousuru", L"", L"テストを実行する", false },
        { L"LM-Vit", L"ふぁいるをほぞんした", L"fairuwohozonsita", L"", L"ファイルを保存した", false },
        { L"LM-Vit", L"あめがふってきた", L"amegahuttekita", L"", L"雨が降ってきた", false },
        { L"LM-Vit", L"しょりがはやくなった", L"syorigahayakunatta", L"", L"処理が速くなった", false },
        { L"LM-Vit", L"せいどがあがった", L"seidogaagatta", L"", L"精度が上がった", false },
        { L"LM-Vit", L"よていをかくにんする", L"yoteiwokakuninsuru", L"", L"予定を確認する", false },
        { L"LM-Vit", L"めーるをへんしんする", L"me-ruwohensinsuru", L"", L"メールを返信する", false },
        { L"LM-Vit", L"こーどをかいている", L"ko-dowokaiteiru", L"", L"コードを書いている", false },
        { L"LM-Vit", L"しゅうまつにりょこうへいく", L"syuumatuniryokouheiku", L"", L"週末に旅行へ行く", false },

        // 3. Full Regression Check from pre.7 -> pre.10 (60 key cases)
        { L"Color", L"#FF0080=", L"#FF0080=", L"", L"rgb(255, 0, 128)", false },
        { L"Color", L"rgb(255,0,128)=", L"rgb(255,0,128)=", L"", L"#FF0080", false },
        { L"Discount", L"5000off20=", L"5000off20=", L"", L"4,000円", false },
        { L"MonthEnd", L"こんげつまつ", L"kongetumatu", L"", L"2026年12月31日", true },
        { L"Postal", L"1000001", L"1000001", L"", L"東京都千代田区千代田", true },
        { L"Radix", L"0xFF=", L"0xFF=", L"", L"255", false },
        { L"Radix", L"255hex=", L"255hex=", L"", L"0xFF", false },
        { L"Unit", L"10inch=", L"10inch=", L"", L"25.4cm", false },
        { L"Temp", L"100c=", L"100c=", L"", L"212°F", false },
        { L"Calc", L"sqrt(144)=", L"sqrt(144)=", L"", L"12", false },
        { L"Era", L"2026ねん", L"2026nen", L"", L"令和8年", true },
        { L"Era", L"れいわ8ねん", L"reiwa8nen", L"", L"2026年", true },
        { L"Tax", L"1000えん", L"1000en", L"", L"1,100円(税込)", true },
        { L"Homophone", L"おんがくをきく", L"ongakuwokiku", L"", L"音楽を聴く", false },
        { L"Homophone", L"しゃしんをとる", L"syasinwotoru", L"", L"写真を撮る", false },
        { L"Homophone", L"えいがをみる", L"eigawomiru", L"", L"映画を観る", false },
        { L"Homophone", L"びょうきがなおる", L"byoukiganaoru", L"", L"病気が治る", false },
        { L"Homophone", L"ばぐがなおる", L"baguganaoru", L"", L"バグが直る", false },
        { L"Homophone", L"こおりがとける", L"koorigatokeru", L"", L"氷が溶ける", false },
        { L"Homophone", L"ほてるにとまる", L"hoterunitomaru", L"", L"ホテルに泊まる", false },
        { L"Homophone", L"しーるをはる", L"si-ruwoharu", L"", L"シールを貼る", false },
        { L"Homophone", L"かさをさす", L"kasawosasu", L"", L"傘を差す", false },
        { L"Homophone", L"あなをほる", L"anawohoru", L"", L"穴を掘る", false },
        { L"Homophone", L"れんらくをたつ", L"renrakuwotatu", L"", L"連絡を断つ", false },
        { L"Homophone", L"あかちゃんがうまれる", L"akatyangaumareru", L"", L"赤ちゃんが産まれる", false },
        { L"Homophone", L"こうほしゃをおす", L"kouhosyawoosu", L"", L"候補者を推す", false },
        { L"Homophone", L"くすりがきく", L"kusurigakiku", L"", L"薬が効く", false },
        { L"Homophone", L"てきをせめる", L"tekiwosemeru", L"", L"敵を攻める", false },
        { L"Homophone", L"たいようがのぼる", L"taiyouganoboru", L"", L"太陽が昇る", false },
        { L"1-Char", L"てがいたい", L"tegaitai", L"", L"手が痛い", false },
        { L"1-Char", L"めがつかれた", L"megatukareta", L"", L"目が疲れた", false },
        { L"1-Char", L"ひをつける", L"hiwotukeru", L"", L"火をつける", false },
        { L"1-Char", L"ゆがわく", L"yugawaku", L"", L"湯が沸く", false },
        { L"1-Char", L"えがうまい", L"egaumai", L"", L"絵が上手い", false },
        { L"Regress", L"きょうはいいてんきですね", L"kyouhaiitenkidesune", L"", L"今日はいい天気ですね", false },
        { L"Regress", L"きのうのごはんがおいしかった", L"kinounogohangaoisikatta", L"", L"昨日のご飯が美味しかった", false },
        { L"Regress", L"ひかきんちゃんねるをみる", L"hikakintyanneruwomiru", L"", L"ヒカキンチャンネルを見る", false },
        { L"Regress", L"かれにとってたいせつなこと", L"karenitottetaisetunakoto", L"", L"彼にとって大切なこと", false },
        { L"Regress", L"はな", L"hana", L"", L"花", false },
    };

    int passed = 0;
    double totalMs = 0.0;
    for (const auto& tc : cases) {
        auto s0 = std::chrono::high_resolution_clock::now();
        auto cands = eng.Convert(tc.reading, tc.rawAscii, false, false, 9, true, false, true, true, tc.prevCtx);
        auto s1 = std::chrono::high_resolution_clock::now();
        double ms = std::chrono::duration<double, std::milli>(s1 - s0).count();
        totalMs += ms;

        bool hit = false;
        std::wstring top = cands.empty() ? L"(empty)" : cands[0].text;
        if (!tc.anyCandidate) {
            hit = (top == tc.expected);
        } else {
            for (const auto& c : cands) {
                if (c.text == tc.expected) { hit = true; break; }
            }
        }
        if (hit) {
            ++passed;
        } else {
            std::wcout << L"[FAIL] " << tc.category << L": " << tc.reading
                       << L" => top=" << top << L" (exp: " << tc.expected << L") [cands:";
            for (size_t i = 0; i < cands.size() && i < 5; ++i) std::wcout << L" " << cands[i].text;
            std::wcout << L"]\n";
        }
    }
    std::wcout << L"Summary: " << passed << L"/" << cases.size()
               << L" passed, avgConv=" << (totalMs / cases.size()) << L" ms\n";
    return (passed == (int)cases.size()) ? 0 : 2;
}
