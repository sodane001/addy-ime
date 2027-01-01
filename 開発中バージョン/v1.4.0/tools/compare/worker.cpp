// Standalone, read-only Space conversion for the side-by-side viewer.
// Each executable uses its own revision of the engine in an empty profile.
#include "../IsolatedTest.h"
#define private public
#include "Dictionary.h"
#undef private
#undef SHGetFolderPathW
#include "../ConvertPart.h"
#include <iostream>
#include <sstream>

static std::string quote(const std::wstring& word) {
    std::string json="\"";
    for (const unsigned char c : SettingsManager::WideToUtf8(word)) {
        if (c=='\\' || c=='"') json+='\\';
        if (c<32) {
            const char* hex="0123456789abcdef";
            json+="\\u00";
            json+=hex[c>>4];
            json+=hex[c&15];
        } else json+=char(c);
    }
    return json+"\"";
}

static std::string convert(DictionaryEngine& eng, const std::wstring& input) {
    if (input.empty() || input.size()>256 || input.find_first_of(L"\t\r\n")!=std::wstring::npos)
        return R"({"error":"length"})";
    bool latin=true;
    for (const auto ch:input) latin=latin && ch<128;
    std::wstring raw=input, kana, buf;
    if (latin) {
        RomajiConverter romaji;
        for (auto& ch:raw) {
            if (ch>=L'A' && ch<=L'Z') ch+=L'a'-L'A';
            romaji.Feed(ch,buf,kana,L"jp",false);
        }
        romaji.FlushPendingN(buf,kana);
        if (!buf.empty()) return R"({"error":"pending"})";
    } else {
        for (auto ch:input) {
            if (ch>=L'ァ' && ch<=L'ヶ') ch-=0x60;
            if ((ch<L'ぁ' || ch>L'ゖ') && !std::wcschr(L"ー、。！？・",ch))
                return R"({"error":"reading"})";
            kana+=ch;
        }
    }
    if (kana.empty()) return R"({"error":"reading"})";
    std::ostringstream result;
    result << "{\"kana\":" << quote(kana) << ",\"parts\":[";
    bool first=true;
    auto part=[&](const std::wstring& reading,const std::vector<CandidateItem>& items) {
        if (!first) result << ',';
        first=false;
        result << "{\"reading\":" << quote(reading) << ",\"items\":[";
        if (items.empty()) result << quote(reading);
        for (size_t i=0;i<items.size() && i<9;++i) {
            if (i) result << ',';
            result << quote(items[i].text);
        }
        result << "]}";
    };
    std::wstring math,unit,mix,exact;
    const bool direct=latin && (DictionaryEngine::TryEvaluateUnitOrRadix(raw,math,unit)
                    || DictionaryEngine::TryEvaluateMathExpr(raw,math) || eng.IsLikelyEnglish(raw)
                    || eng.TryMixedSentenceConvert(raw,false,mix,exact));
    if (direct || eng.HasUserWord(kana,raw)) {
        part(kana,eng.Convert(kana,raw,false,true,9,true,false,true,true,L""));
    } else {
        const auto pieces=eng.SegmentIntoClauses(kana,false);
        std::wstring previous;
        for (size_t i=0;i<pieces.size();++i) {
            auto list=ConvertPart(eng,i,pieces[i],false,9,true,false,true,true,previous);
            part(pieces[i],list);
            if (!list.empty()) previous=list[0].text;
        }
    }
    if (first) return R"({"error":"reading"})";
    result << "]}";
    return result.str();
}

static int serve(std::wstring dir) {
    if (dir.empty()) return 2;
    if (dir.back()!=L'\\') dir+=L'\\';
    DictionaryEngine eng;
    if (!eng.OpenMappedDictsFromPaths(dir+L"addy_dict.bin",dir+L"addy_en.bin",dir+L"addy_net.bin",
                                      dir+L"addy_extra.bin",dir+L"addy_lm.bin",dir+L"addy_stat.bin")
        || !eng.HasStatModel() || !eng._span137.IsOpen() || !eng._examples137.IsOpen()) return 3;
#if ADDY_COMPARE_VERSION == 138
    if (!eng._glyph138.IsOpen() || !eng._semantic138.IsOpen()) return 4;
#endif
    std::string line;
    while (std::getline(std::cin,line)) {
        if (!line.empty() && line.back()=='\r') line.pop_back();
        if (line.find('\0')!=std::string::npos || line.size()>1024)
            std::cout << R"({"error":"length"})" << std::endl;
        else std::cout << convert(eng,SettingsManager::Utf8ToWide(line)) << std::endl;
    }
    return 0;
}

int wmain(int argc,wchar_t** argv) {
    if (argc!=2 || FAILED(CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED))) return 1;
    const int code=serve(argv[1]);
    CoUninitialize();
    return code;
}
