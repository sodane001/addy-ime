// Short phrase and candidate priority checks for Addy IME v1.3.7.
// Compile with C++17, Unicode, tools and src/ime_core in the include path.
// Run with the dict folder as the sole argument. Never contact MS-IME.
#include "IsolatedTest.h"
#include "Dictionary.h"
#include "ConvertPart.h"
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

using W = std::wstring;

static int checked = 0;
static int failures = 0;
static void check(bool test, const char* name) {
    ++checked;
    if (!test) { std::fprintf(stderr, "FAILED: %s\n", name); ++failures; }
}
static std::string utf8(const W& s) {
    const int n = WideCharToMultiByte(CP_UTF8, 0, s.data(), int(s.size()), nullptr, 0, nullptr, nullptr);
    std::string text(n, '\0');
    if (n) WideCharToMultiByte(CP_UTF8, 0, s.data(), int(s.size()), text.data(), n, nullptr, nullptr);
    return text;
}
struct Result {
    W text;
    std::vector<W> first;
    bool has(const W& surface) const {
        return std::find(first.begin(), first.end(), surface) != first.end();
    }
};
static Result space(DictionaryEngine& engine, const W& reading, bool learn = true) {
    Result result;
    auto segs = engine.SegmentIntoClauses(reading, false, learn);
    W prev;
    for (size_t i=0; i<segs.size(); ++i) {
        auto list = ConvertPart(engine, i, segs[i], false, 9, true, learn, true, true, prev);
        if (i==0) for (const auto& candidate : list) result.first.push_back(candidate.text);
        prev = list.empty() ? segs[i] : list.front().text;
        result.text += prev;
    }
    return result;
}
static void expect(DictionaryEngine& e, const W& r, const W& s, const char* name) {
    auto result = space(e,r);
    if (result.text != s) std::fprintf(stderr, "%s -> %s, expected %s\n", utf8(r).c_str(),
                                       utf8(result.text).c_str(), utf8(s).c_str());
    check(result.text == s, name);
}
int wmain(int argc, wchar_t** argv) {
    if (argc != 2) return 2;
    W dir = W(argv[1])+L"\\";
    // Refuse to create even a test preference outside the unique directory
    // allocated by IsolatedTest.h. A fixture must never replace a file.
    wchar_t mock[MAX_PATH] = {};
    if (FAILED(AddyTest::Folder(nullptr, CSIDL_LOCAL_APPDATA, nullptr, 0, mock))) return 3;
    const W profile = W(mock)+L"\\AddyIME";
    if (SettingsManager::GetDataDir()!=profile ||
        SettingsManager::GetUserDictPath()!=profile+L"\\user_dict.tsv" ||
        SettingsManager::GetLearningPath()!=profile+L"\\learning.tsv" ||
        SettingsManager::GetCandPrefsPath()!=profile+L"\\cand_prefs.tsv") return 3;
    {
        DictionaryEngine engine;
        engine.OpenMappedDictsFromPaths(dir+L"addy_dict.bin", dir+L"addy_en.bin", dir+L"addy_net.bin",
                                        dir+L"addy_extra.bin", dir+L"addy_lm.bin", dir+L"addy_stat.bin");
        if (!engine.HasStatModel()) return 4;
        AddyShortPhrase phrases;
        if (!phrases.Open(dir+L"addy_short.bin")) return 4;
        const W form = L"かーてんあけとこっか";
        const W resolved = L"カーテン開けとこっか";
        auto question = phrases.FollowUp136(form + L"！？", 31);
        check(question.text == resolved + L"！？" && question.consumed == form.size(),
              "spoken form keeps punctuation");
        check(phrases.FollowUp136(form, 0).text.empty(), "disabled phrase feature");
        check(phrases.FollowUp136(form, 30).text.empty(), "disabled curated lookups");
        check(phrases.FollowUp136(L"みょうじてんだよ", 31).text.empty(), "no invented conjugation");
        check(phrases.FollowUp136(L"ああああああああああああああああああああああああああああああああああてんの", 31).text.empty(),
              "length bound");
        expect(engine, form, resolved, "unvoiced te-form in a sentence");
        expect(engine, L"ほんよんどこっか", L"本読んどこっか", "voiced te-form in a sentence");
        expect(engine, L"きょうくん", L"教訓", "registered compound");
        expect(engine, L"うんそうする", L"運送する", "ambiguous response prefix");
        expect(engine, L"はいそうします", L"配送します", "ambiguous polite response prefix");
        expect(engine, L"じかんない", L"時間内", "short compound preserved");
        expect(engine, L"そうさ", L"操作", "ambiguous noun preserved");
        for (const auto* stem : { L"かいしゃいんの", L"きょういくの", L"なべしまって", L"はしもとって",
                                  L"かさない", L"きっている", L"はらいたい", L"かいしゃくんの" }) {
            check(phrases.Find(stem,1,3,6).text.empty() &&
                  phrases.FollowUp136(stem,31).text.empty(), "word boundary protection");
        }
        for (const auto& v : std::vector<std::vector<W>>{
                {L"だめか",L"だめか",L"ダメカ"}, {L"うんうん",L"うんうん",L"ウンウン"},
                {L"めのまえ",L"目の前",L"眼の前"}, {L"これかたして",L"これ片して",L"これか足して"}}) {
            const auto& r=v[0]; const auto& preferred=v[1]; const auto& alternative=v[2];
            auto initial = space(engine,r);
            check(initial.text==preferred && initial.has(alternative), "alternative remains reachable");
            engine.AdjustCandidatePref(r, alternative, 1);
            expect(engine,r,alternative,"pin");
            engine.AdjustCandidatePref(r, L"", 0);
            engine.AdjustCandidatePref(r, preferred, -1);
            check(space(engine,r).text!=preferred, "demote");
            engine.AdjustCandidatePref(r, preferred, -2);
            auto hidden = space(engine,r);
            check(hidden.text!=preferred && !hidden.has(preferred), "hidden item");
            engine.AdjustCandidatePref(r, L"", 0);
            expect(engine, r, preferred, "clear overrides");
        }
        engine.AdjustCandidatePref(form, resolved, -2);
        check(space(engine,form).text!=resolved,"whole-phrase hide");
        engine.AdjustCandidatePref(form,L"",0);
        check(engine.RecordLearning(L"めのまえ", L"眼の前", L"", L"目の前"),"explicit selection");
        expect(engine,L"めのまえ",L"眼の前","explicit learning before short phrase");
        engine.AdjustCandidatePref(L"めのまえ",L"",0);
        engine.AdjustCandidatePref(L"うん", L"運", 1);
        check(space(engine,L"うんみたよ").text!=L"うん見たよ","pinned partial reading");
        engine.AdjustCandidatePref(L"うん",L"",0);
    }
    {
        const std::string data = utf8(L"だめか\tダメ課\t名詞\nうん\t運\t名詞\n");
        HANDLE h = CreateFileW(SettingsManager::GetUserDictPath().c_str(), GENERIC_WRITE,
                               0, nullptr, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (h == INVALID_HANDLE_VALUE) return 5;
        DWORD wrote = 0;
        const bool ok = WriteFile(h, data.data(), DWORD(data.size()), &wrote, nullptr)!=0;
        CloseHandle(h);
        if (!ok || wrote != data.size()) return 5;
        DictionaryEngine engine;
        engine.OpenMappedDictsFromPaths(dir+L"addy_dict.bin", dir+L"addy_en.bin", dir+L"addy_net.bin",
                                        dir+L"addy_extra.bin", dir+L"addy_lm.bin", dir+L"addy_stat.bin");
        expect(engine, L"だめか", L"ダメ課", "registered whole reading");
        check(space(engine,L"うんみたよ").text!=L"うん見たよ", "registered partial reading");
    }
    // Only the three fixtures under the isolated profile are removed.
    for (const auto* f : { L"\\user_dict.tsv", L"\\learning.tsv", L"\\cand_prefs.tsv" })
        DeleteFileW((profile+f).c_str());
    std::printf("checked=%d failures=%d\n",checked,failures);
    return failures ? 1 : 0;
}
