// Standalone checks for the optional noun + verb fallback.
// Run: short_pair_unit.exe dict\addy_stat.bin
#include "ShortPair136.h"
#include <cstdio>

int wmain(int argc, wchar_t** argv) {
    MappedStatDict dict;
    if (argc != 2 || !dict.Open(argv[1])) return 2;
    int total = 0, bad = 0;
    auto check = [&](const wchar_t* reading, const wchar_t* expected) {
        auto m = AddyShortPair136::Find(reading, dict);
        ++total;
        if (m.text != expected || (!m.text.empty() && (m.Curated() || m.kind != 3 || !m.consumed))) {
            std::fwprintf(stderr, L"%ls -> %ls; expected %ls\n", reading, m.text.c_str(), expected);
            ++bad;
        }
    };
    check(L"はみせて", L"歯見せて");
    check(L"はぬけた", L"歯抜けた");
    check(L"はみせて！", L"歯見せて！");
    check(L"はぬけた？", L"歯抜けた？");
    check(L"おんりょうさげて", L"音量下げて");
    check(L"たまごわって", L"卵割って");
    check(L"あさおきたい", L"朝起きたい");
    check(L"えいがみた？", L"映画見た？");
    check(L"おゆぬいちゃった", L"お湯抜いちゃった");
    check(L"おふろわかしといて", L"お風呂沸かしといて");
    check(L"おゆわかしてくれる？", L"お湯沸かしてくれる？");
    check(L"あさおきません", L"朝起きません");
    check(L"あさおきなかった", L"朝起きなかった");
    check(L"かさかりたよ", L"傘借りたよ");
    check(L"かぜひいた", L"風邪引いた");
    // Do not replace a plausible single predicate or a compound verb.
    for (auto y : {L"はなかった", L"さかなかった", L"くさかった", L"かわいたんだ",
                   L"かきあげた", L"かきあげます", L"はりかえた", L"とりかえた",
                   L"はなしあった", L"はなしはじめた", L"みせはじめた", L"うみだした",
                   L"きずついて", L"さかのぼった", L"いきのこりかけた", L"ちからつきます",
                   L"かぎとって", L"あさおきだ", L"たまごわっだ", L"かぜひいで", L"はみせ",
                   L"はぬけだ", L"はみせてつづき", L"", L"？？？", L"1234", L"abc", L"はぬけた！abc",
                   L"あいうえおかきくけこさしすせそたちつてとなにぬねの"}) check(y, L"");
    dict.Close();
    check(L"はみせて", L"");
    std::printf("short_pair_unit: %d passed, %d failed\n", total - bad, bad);
    return bad != 0;
}
