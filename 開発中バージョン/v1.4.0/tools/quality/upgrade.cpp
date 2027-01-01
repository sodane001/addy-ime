// Compile twice. The older engine writes a synthetic profile that the newer
// engine reads from a fresh process. This code never uses the real AppData.
#include <windows.h>
#include <shlobj.h>
#include <algorithm>
#include <string>
#include <fstream>
#include <cstdio>
#include <filesystem>

static std::wstring profile;
static HRESULT WINAPI TestProfile(HWND, int id, HANDLE, DWORD, LPWSTR out) {
    if (!out || (id & 0xff) != CSIDL_LOCAL_APPDATA || profile.empty() || profile.size() >= MAX_PATH)
        return E_FAIL;
    std::copy(profile.begin(), profile.end(), out);
    out[profile.size()] = 0;
    return S_OK;
}
#define SHGetFolderPathW TestProfile
#include "Dictionary.h"
#undef SHGetFolderPathW
#include "../ConvertPart.h"

int wmain(int argc, wchar_t** argv) {
    namespace fs = std::filesystem;
    if (argc != 3 && !(argc==4 && std::wstring(argv[3])==L"--settings")) return 2;
    const auto root = fs::canonical(argv[2]);
    if (root.parent_path() != fs::canonical(fs::temp_directory_path()) ||
        root.filename().wstring().find(L"AddyUpgrade-") != 0) return 3;
    profile = root.wstring();
    if (profile.size() + 60 >= MAX_PATH) return 4;
    const auto folder = root / L"AddyIME";
#ifdef ADDY_RANK_138
    if (!fs::is_regular_file(folder / L"user_dict.tsv")) return 5;
#else
    if (!fs::is_empty(root) || !fs::create_directory(folder)) return 5;
#endif
    if (SettingsManager::GetUserDictPath() != (folder / L"user_dict.tsv").wstring()) return 6;
    const auto dir = fs::canonical(argv[1]).wstring() + L"\\";
    DictionaryEngine engine;
    if (!engine.OpenMappedDictsFromPaths(dir + L"addy_dict.bin", dir + L"addy_en.bin", dir + L"addy_net.bin",
        dir + L"addy_extra.bin", dir + L"addy_lm.bin", dir + L"addy_stat.bin") || !engine.HasStatModel()) return 7;

#ifndef ADDY_RANK_138
    std::ofstream dict(folder / L"user_dict.tsv", std::ios::binary);
    dict << u8"すすむさん\t歩夢さん\t名詞\t\t\nぴーてぃーえー\tＰＴＡ\t名詞\t\t\n";
    dict << u8"じんこうちのう\t人工知能部\t名詞\t\t\nいっぽん\t一本社\t名詞\t\t\n";
    dict.close();
    if (!dict) return 8;
    engine.EnsureLoaded();
    engine.AdjustCandidatePref(L"さとうちゃん", L"砂糖ちゃん", 1);
    engine.AdjustCandidatePref(L"さきさんは", L"早紀さんは", -2);
    engine.AdjustCandidatePref(L"しーえすぶい", L"CSV", -2);
    engine.AdjustCandidatePref(L"もうでる", L"もう出る", -2);
    engine.AdjustCandidatePref(L"いつきた", L"五木田", 1);
    engine.AdjustCandidatePref(L"さいそくに", L"細則に", 1);
    engine.AdjustCandidatePref(L"かいせつした", L"開設した", -2);
    engine.AdjustCandidatePref(L"とらせて", L"取らせて", 1);
    if (!engine.RecordLearning(L"いとうさんは", L"伊東さんは", L"", L"伊藤さんは") ||
        !engine.RecordLearning(L"おはしとる", L"お箸とる", L"", L"お箸取る") ||
        !engine.RecordLearning(L"まなぶくん", L"学君", L"", L"学くん")) return 9;
    std::puts("v1.3.7 wrote the test preferences and history");
    return 0;
#else
    engine.EnsureLoaded();
    const auto sentence = [&](const wchar_t* reading, bool learn) {
        std::wstring result, prev;
        const auto split = engine.SegmentIntoClauses(reading, false, learn);
        for (size_t i = 0; i < split.size(); ++i) {
            const auto c = ConvertPart(engine, i, split[i], false, 9, true, learn, true, true, prev);
            prev = c.empty() ? split[i] : c[0].text;
            result += prev;
        }
        return result;
    };
    const auto one = [&](const wchar_t* r) {
        engine.SegmentIntoClauses(L"", false);
        return engine.ConvertClause(r, r, false, false, 9, true, true, true, true, L"");
    };
    int failed = 0, total = 0;
    const auto check = [&](const char* label, bool ok) {
        std::printf("%s %s\n", ok ? "PASS" : "FAIL", label);
        ++total;
        if (!ok) ++failed;
    };
    check("pin on first conversion after upgrade", sentence(L"さとうちゃん", false) == L"砂糖ちゃん");
    const auto hidden = [&](const wchar_t* reading, const wchar_t* word) {
        const auto c = one(reading);
        return !c.empty() && std::none_of(c.begin(), c.end(), [&](const auto& x){ return x.text == word; });
    };
    check("hidden name", hidden(L"さきさんは", L"早紀さんは"));
    check("hidden initialism", hidden(L"しーえすぶい", L"CSV"));
    check("hidden short expression", hidden(L"もうでる", L"もう出る"));
    check("pinned name beats a short expression", sentence(L"いつきた", true) == L"五木田");
    const auto registered = [&](const wchar_t* reading, const wchar_t* word) {
        const auto c = one(reading);
        return !c.empty() && c[0].text == word && c[0].isUserWord;
    };
    check("registered name", registered(L"すすむさん", L"歩夢さん"));
    check("registered initialism", registered(L"ぴーてぃーえー", L"ＰＴＡ"));
    check("registered technical term", registered(L"じんこうちのう", L"人工知能部"));
    check("registered counter homophone", registered(L"いっぽん", L"一本社"));
    check("pin wins over surrounding words", sentence(L"さいそくになりすみません", false).find(L"細則に") == 0);
    for (bool known : {true, false}) {
        engine.SetLeft(L"アマチュア無線の局を", known ? L"あまちゅあむせんのきょくを" : L"");
        check(known ? "hidden following a commit" : "hidden following text only",
              hidden(L"かいせつした", L"開設した"));
        engine.SetLeft(L"工場の内部を", known ? L"こうじょうのないぶを" : L"");
        check(known ? "pin following a commit" : "pin following text only",
              sentence(L"とらせて", false) == L"取らせて");
        engine.ClearLeft();
    }
    check("learned family name with a different particle", sentence(L"いとうさんとはなす", true) == L"伊東さんと話す");
    check("learning disabled for a family name", sentence(L"いとうさんとはなす", false) == L"伊藤さんと話す");
    check("learned given name and title", sentence(L"まなぶくん", true) == L"学君");
    check("learning disabled for a given name", sentence(L"まなぶくん", false) == L"学くん");
    check("new short expression respects an earlier choice", sentence(L"おはしとる", true) == L"お箸とる");
    check("new short expression when learning is disabled", sentence(L"おはしとる", false) == L"お箸取る");
    if (argc==4) {
        SettingsManager manager;
        const auto& cfg=manager.Get();
        check("settings: candidate limit and delay",cfg.maxCandidates==12 && cfg.autoConvertDelayMs==675);
        check("settings: fallback, learning and prediction",
              !cfg.useMsImeFallback && !cfg.enableLearning && cfg.enablePrediction);
        check("settings: dynamic conversion and history",!cfg.enableDynamicConvert && !cfg.saveConversionHistory);
        check("entry saved with v1.3.7 settings",registered(L"りんじけんさ",L"臨時検査班"));
        check("entry saved with v1.3.8 settings",registered(L"しけんとう",L"試験棟Ｂ"));
        check("raw input key from settings",engine.HasUserWord(L"",L"labqa"));
    }
    std::printf("v1.3.8 read profile: %d passed, %d failed\n", total - failed, failed);
    return failed ? 1 : 0;
#endif
}
