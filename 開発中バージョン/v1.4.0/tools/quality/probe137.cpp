// Developer-only feature export. Never used by an installed IME.
// probe137.exe dict inputs.tsv output.tsv
// probe137.exe --score model.bin output.tsv scores.tsv
#include "../IsolatedTest.h"
#define ADDY_PROBE_137
#include "Dictionary.h"
#undef SHGetFolderPathW
#include "../ConvertPart.h"
#include <fstream>
#include <iomanip>
#include <sstream>

namespace S=AddySpan137;
static std::wstring decode(const std::string& s) {
    int n=MultiByteToWideChar(CP_UTF8,0,s.data(),(int)s.size(),nullptr,0);
    std::wstring w(n,0);
    MultiByteToWideChar(CP_UTF8,0,s.data(),(int)s.size(),w.data(),n);
    return w;
}
static std::string encode(const std::wstring& w) {
    int n=WideCharToMultiByte(CP_UTF8,0,w.data(),(int)w.size(),nullptr,0,nullptr,nullptr);
    std::string s(n,0);
    WideCharToMultiByte(CP_UTF8,0,w.data(),(int)w.size(),s.data(),n,nullptr,nullptr);
    return s;
}
static int rescore(wchar_t** argv) {
    AddyContextModel net;
    AddyContextModel::Workspace work;
    if (!net.Open(argv[2],true)) return 5;
    std::ifstream in(argv[3],std::ios::binary);
    std::ofstream out(argv[4],std::ios::binary);
    if (!in || !out) return 3;
    std::string line;
    std::wstring old;
    std::unique_ptr<S::Sentence> state;
    out << std::fixed << std::setprecision(5);
    while (std::getline(in,line)) {
        std::istringstream row(line);
        std::string field;
        for(int j=0;j<5;++j) std::getline(row,field,'\t');
        const auto text=decode(field);
        std::getline(row,field,'\t');
        const auto alt=decode(field);
        S::Features f={};
        for(int j=0;j<=S::Suffix;++j) if(!(row>>f[j])) return 4;
        if (text!=old) {
            old=text;
            state=std::make_unique<S::Sentence>(net,old,work);
        }
        if (!state || f[S::Prefix]<0 || f[S::Suffix]<0 ||
            f[S::Prefix]+f[S::Suffix]>=std::min(alt.size(),text.size())) return 6;
        S::Neural(*state,alt,f);
        for(size_t j=S::Blank;j<S::ExampleSupportA;++j) if (j<S::Echo || j>S::Common)
            out << (j==S::Blank?"":"\t") << f[j];
        out << '\n';
    }
    return out.good()?0:7;
}
int wmain(int argc,wchar_t** argv) {
    if (argc==5 && std::wstring(argv[1])==L"--score") return rescore(argv);
    if (argc!=4) return 1;
    CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED);
    const auto dir=std::wstring(argv[1])+L"\\";
    DictionaryEngine engine;
    for (const auto* key:{L"grammar137",L"endings137",L"counter137",L"boundary137"})
        engine.SetTuneByName(key,0);
    if (!engine.OpenMappedDictsFromPaths(dir+L"addy_dict.bin",dir+L"addy_en.bin",dir+L"addy_net.bin",
        dir+L"addy_extra.bin",dir+L"addy_lm.bin",dir+L"addy_stat.bin")) return 2;
    std::ifstream in(argv[2],std::ios::binary);
    std::ofstream out(argv[3],std::ios::binary);
    if(!in || !out) return 3;
    std::string line;
    out << std::fixed << std::setprecision(5);
    while (std::getline(in,line)) {
        if (!line.empty() && line.back()=='\r') line.pop_back();
        size_t i=line.find('\t'),j=line.find('\t',i+1);
        if (j==std::string::npos) return 4;
        const auto kana=decode(line.substr(i+1,j-i-1));
        S::records.clear();
        const auto parts=engine.SegmentIntoClauses(kana,false,false);
        std::wstring whole,prev;
        std::vector<size_t> offsets;
        for (size_t k=0;k<parts.size();++k) {
            const auto choices=ConvertPart(engine,k,parts[k],false,9,true,false,true,true,prev);
            offsets.resize(S::records.size(),whole.size());
            prev=choices.empty()?parts[k]:choices.front().text;
            whole+=prev;
        }
        for(size_t k=0;k<offsets.size();++k) {
            const auto& q=S::records[k];
            const auto off=offsets[k];
            if (whole.substr(off,q.a.size())!=q.a) continue;
            out << line.substr(0,i) << '\t' << encode(whole) << '\t' << off << '\t' << encode(q.b)
                << '\t' << encode(q.text) << '\t' << encode(q.replacement);
            for(size_t j=0;j<S::ExampleSupportA;++j) out << '\t' << q.f[j];
            out << '\n';
        }
    }
    CoUninitialize();
    return out.good()?0:7;
}
