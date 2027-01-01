#include <windows.h>
#include <io.h>
#include <fcntl.h>
#include <iostream>
#include <string>
#include <vector>
#include "Dictionary.h"

int wmain() {
    _setmode(_fileno(stdout), _O_U8TEXT);
    DictionaryEngine eng;
    eng.OpenMappedDictsFromPaths(
        L"d:\\自作ソフト\\Addy IME\\開発中バージョン\\v1.2.0-pre.12\\dict\\addy_dict.bin",
        L"d:\\自作ソフト\\Addy IME\\開発中バージョン\\v1.2.0-pre.12\\dict\\addy_en.bin",
        L"d:\\自作ソフト\\Addy IME\\開発中バージョン\\v1.2.0-pre.12\\dict\\addy_net.bin",
        L"d:\\自作ソフト\\Addy IME\\開発中バージョン\\v1.2.0-pre.12\\dict\\addy_extra.bin",
        L"d:\\自作ソフト\\Addy IME\\開発中バージョン\\v1.2.0-pre.12\\dict\\addy_lm.bin"
    );

    // Brutal everyday Japanese sentences — NO cherry-picking!
    std::vector<std::pair<const wchar_t*, const wchar_t*>> tests = {
        // 1. Everyday Hiragana words that MUST NOT become forced Kanji ateji or Katakana!
        { L"ありがとう", L"ありがとう" },
        { L"よろしく", L"よろしく" },
        { L"すみません", L"すみません" },
        { L"ごめんなさい", L"ごめんなさい" },
        { L"すごく", L"すごく" },
        { L"とても", L"とても" },
        { L"やっぱり", L"やっぱり" },
        { L"ちょっと", L"ちょっと" },
        { L"ちゃんと", L"ちゃんと" },
        { L"そろそろ", L"そろそろ" },
        { L"とりあえず", L"とりあえず" },
        { L"ちなみに", L"ちなみに" },
        { L"もちろん", L"もちろん" },
        { L"なるほど", L"なるほど" },
        { L"せっかく", L"せっかく" },
        { L"わざわざ", L"わざわざ" },
        { L"いきなり", L"いきなり" },
        { L"いろいろ", L"いろいろ" },
        { L"なかなか", L"なかなか" },
        { L"みんな", L"みんな" },
        { L"かわいい", L"かわいい" },
        { L"すごい", L"すごい" },
        { L"やばい", L"やばい" },
        { L"たぶん", L"たぶん" },
        { L"きっと", L"きっと" },
        { L"まだ", L"まだ" },
        { L"もう", L"もう" },
        { L"でも", L"でも" },
        { L"しかし", L"しかし" },
        { L"だから", L"だから" },

        // 2. Real casual & everyday Japanese sentences!
        { L"きょうはちょっとつかれたな", L"今日はちょっと疲れたな" },
        { L"あしたはいそがしいからむりかも", L"明日は忙しいから無理かも" },
        { L"それすごくいいね", L"それすごくいいね" },
        { L"やっぱりやめておこう", L"やっぱりやめておこう" },
        { L"そろそろかえろうかな", L"そろそろ帰ろうかな" },
        { L"とりあえずためしてみる", L"とりあえず試してみる" },
        { L"ちなみにこれはむりょうです", L"ちなみにこれは無料です" },
        { L"もちろんだいじょうぶですよ", L"もちろん大丈夫ですよ" },
        { L"せっかくきたのにざんねん", L"せっかく来たのに残念" },
        { L"わざわざありがとうございます", L"わざわざありがとうございます" },
        { L"ちゃんとやらないとだめだよ", L"ちゃんとやらないとダメだよ" },
        { L"いろいろかんがえてみた", L"いろいろ考えてみた" },
        { L"なかなかうまくいかないな", L"なかなかうまくいかないな" },
        { L"みんなであそびにいこう", L"みんなで遊びに行こう" },
        { L"そのねこすごくかわいいね", L"その猫すごくかわいいね" },
        { L"きょうのばんごはんはなににする", L"今日の晩ご飯は何にする" },
        { L"あさからあめがふっている", L"朝から雨が降っている" },
        { L"でんしゃがおくれてちこくした", L"電車が遅れて遅刻した" },
        { L"ぱそこんのちょうしがわるい", L"パソコンの調子が悪い" },
        { L"あたらしいすまほがほしい", L"新しいスマホが欲しい" },
        { L"べんきょうがつかれてねむい", L"勉強が疲れて眠い" },
        { L"このえいがめちゃくちゃおもしろい", L"この映画めちゃくちゃ面白い" },
        { L"おなかすいたからなにかたべたい", L"お腹空いたから何か食べたい" },
        { L"じかんがないからいそがないと", L"時間がないから急がないと" },
        { L"わかりやすくてたすかります", L"分かりやすくて助かります" },
        { L"もうすこしだけまってください", L"もう少しだけ待ってください" },
        { L"たぶんあしたにはおわるはず", L"たぶん明日には終わるはず" },
        { L"ほんとうにありがとう", L"本当にありがとう" },
        { L"どこにいけばいいかわからない", L"どこに行けばいいか分からない" },
        { L"なにかもんだいがあればおしえて", L"何か問題があれば教えて" },
    };

    int okCount = 0;
    for (const auto& kv : tests) {
        auto cands = eng.Convert(kv.first, kv.first, false, false, 9, true, false, true, true);
        std::wstring top = cands.empty() ? L"(empty)" : cands[0].text;
        bool match = (top == kv.second);
        if (match) ++okCount;
        std::wcout << (match ? L"[ OK ] " : L"[BAD ] ") << kv.first << L" => " << top;
        if (!match) std::wcout << L"   (expected: " << kv.second << L")";
        std::wcout << L"\n";
    }
    std::wcout << L"\nBRUTAL REAL-WORLD SCORE: " << okCount << L" / " << tests.size() << L"\n";
    return 0;
}
