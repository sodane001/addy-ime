// Standalone ADSP lookup checks. Run: short_inflection_unit.exe dict\addy_short.bin
#include "ShortPhrase.h"
#include <cstdio>

int wmain(int argc, wchar_t** argv) {
    AddyShortPhrase table;
    if (argc != 2 || !table.Open(argv[1])) return 2;
    int total = 0, bad = 0;
    auto check = [&](const wchar_t* y, const wchar_t* expected, int flags = 2 | 16) {
        const auto m = table.Find(y, flags, 3, 6);
        ++total;
        if (m.text != expected) {
            std::fwprintf(stderr, L"%ls -> %ls; expected %ls\n", y, m.text.c_str(), expected);
            ++bad;
        }
    };
    // Voicing of て / た after the different kinds of 音便.
    check(L"いえにおいで", L"");
    check(L"いえにおいで？", L"");
    check(L"つくえにおいで", L"");
    check(L"いえにおいただ", L"");
    check(L"いえにおいだ", L"");
    check(L"いえにおいた", L"家に置いた");
    check(L"いえにおいて！", L"家に置いて！");
    check(L"いえにおいてください", L"家に置いてください");
    check(L"いえにおいて", L"", 2);
    check(L"あかでかいた", L"赤で書いた");
    check(L"あかでかいたい", L"");
    check(L"あかでかいで", L"");
    check(L"あかでかきたい", L"赤で書きたい");
    check(L"あかでかきて", L"");
    check(L"うみでおよいだ", L"海で泳いだ");
    check(L"うみでおよいた", L"");
    check(L"えきへいそいで", L"駅へ急いで");
    check(L"えきへいそいて", L"");
    check(L"こめをといで", L"米を研いで");
    check(L"こめをといて", L"");
    check(L"ほんをよんだ", L"本を読んだ");
    check(L"ほんをよんて", L"");
    check(L"いしをよんで", L"医師を呼んで");
    check(L"いしをよんた", L"");
    check(L"いえにはいって", L"家に入って");
    check(L"いえにかえって", L"家に帰って");
    check(L"いえをかった", L"家を買った");
    check(L"いぬをかった", L"犬を飼った");
    check(L"いえにかえっだ", L"");
    check(L"いえにかえったい", L"");
    check(L"いえにかえりたい", L"家に帰りたい");
    check(L"いえにかえりた", L"");
    check(L"ははもいきます", L"母も行きます");
    check(L"かじがおきた", L"火事が起きた");
    check(L"えきでおりて", L"駅で降りて");
    check(L"ごごはやすみです", L"午後は休みです");
    check(L"となりのおくさんです", L"隣の奥さんです");
    check(L"みっつのねがいです", L"三つの願いです");
    // Literal entries must retain priority, even if their reading ends in て.
    check(L"おんせんにいって", L"温泉に行って", 2);
    check(L"いえにおい", L"家に置い", 2);
    std::printf("short_inflection_unit: %d passed, %d failed\n", total - bad, bad);
    return bad != 0;
}
