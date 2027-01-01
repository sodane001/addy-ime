// Development-only candidate export for v1.3.8. Compile with the v1.3.7
// headers. The ADDY_PROBE_137 hook captures candidates before its last
// rank adjustment. For continuation inputs the development script lifts
// one early exit in a disposable header copy. No user files or MS-IME.
#include "../IsolatedTest.h"
#define ADDY_PROBE_137
#define private public
#include "Dictionary.h"
#undef private
#undef SHGetFolderPathW
#include "../ConvertPart.h"
#include <fstream>
#include <iomanip>

namespace S = AddySpan137;
static std::wstring decode(const std::string& s) {
    const int size=MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,s.data(),(int)s.size(),nullptr,0);
    std::wstring w(size,0);
    MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,s.data(),(int)s.size(),w.data(),size);
    return w;
}
static std::string encode(const std::wstring& w) {
    const int n=WideCharToMultiByte(CP_UTF8,0,w.data(),(int)w.size(),nullptr,0,nullptr,nullptr);
    std::string s(n,0);
    WideCharToMultiByte(CP_UTF8,0,w.data(),(int)w.size(),s.data(),n,nullptr,nullptr);
    return s;
}
int wmain(int argc,wchar_t** argv) {
    if (argc!=4) return 1;
    CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED);
    const auto dir=std::wstring(argv[1])+L"\\";
    DictionaryEngine engine;
    if (!engine.OpenMappedDictsFromPaths(dir+L"addy_dict.bin",dir+L"addy_en.bin",dir+L"addy_net.bin",
        dir+L"addy_extra.bin",dir+L"addy_lm.bin",dir+L"addy_stat.bin") ||
        !engine._span137.IsOpen() || !engine._examples137.IsOpen()) return 2;
    std::ifstream in(argv[2],std::ios::binary);
    std::ofstream out(argv[3],std::ios::binary);
    if(!in || !out) return 3;
    std::string line;
    out << std::setprecision(9);
    AddyContextModel::Workspace workspace;
    std::wstring cached;
    std::unique_ptr<S::Sentence> state;
    while (std::getline(in,line)) {
        if (!line.empty() && line.back()=='\r') line.pop_back();
        const auto i=line.find('\t');
        if (i==std::string::npos) return 4;
        const auto j=line.find('\t',i+1);
        const auto kana=decode(line.substr(i+1,j==line.npos?line.npos:j-i-1));
        std::wstring whole,prev;
        engine.ClearLeft();
        if (j!=line.npos) {
            const auto m=line.find('\t',j+1),n=line.find('\t',m+1);
            if (m==line.npos || n==line.npos) return 5;
            prev=decode(line.substr(j+1,m-j-1));
            engine.SetLeft(decode(line.substr(m+1,n-m-1)),decode(line.substr(n+1)));
            if (engine.UseLeft().empty()) continue;
        }
        S::records.clear();
        workspace.Clear();
        state.reset();
        const auto parts=engine.SegmentIntoClauses(kana,false,false);
        if (j!=line.npos && line.back()!='\t' && !engine.LeftWords()) continue;
        std::vector<std::pair<size_t,size_t>> offsets;
        for (size_t k=0;k<parts.size();++k) {
            const auto choices=ConvertPart(engine,k,parts[k],false,9,true,false,true,true,prev);
            offsets.resize(S::records.size(),std::make_pair(whole.size(),k));
            prev=choices.empty()?parts[k]:choices.front().text;
            whole+=prev;
        }
        for(size_t k=0;k<offsets.size();++k) {
            const auto& q=S::records[k];
            const auto off=offsets[k].first;
            // Do not teach a preference if a subsequent grammar rule has
            // already replaced the proposed head, or no surrounding text exists.
            if (whole.substr(off,q.a.size())!=q.a || (parts.size()<2 && j==line.npos) || q.text.size()<5) continue;
            S::Features f=q.f;
            if (f[S::RankOdds]<-12.f || f[S::Context]<3 ||
                (f[S::TextGap]<-16.f && f[S::RankOdds]<-2.f)) continue;
            if (!state || cached!=q.text) {
                cached=q.text;
                state=std::make_unique<S::Sentence>(engine._span137,cached,workspace);
            }
            S::Neural(*state,q.replacement,f);
            const auto examples=engine._examples137.Compare(q.text,q.replacement,(size_t)f[S::Prefix],(size_t)f[S::Suffix]);
            std::copy(examples.begin(),examples.end(),f.begin()+S::ExampleSupportA);
            const auto& reading=parts[offsets[k].second];
            const auto left=q.text.substr(0,(size_t)(f[S::Prefix]-f[S::InnerL]));
            const bool travel=q.a.rfind(L"行っ",0)==0 && q.b.rfind(L"入っ",0)==0 &&
                reading.rfind(L"いっ",0)==0 && !DictionaryEngine::EnterIdiom136(left);
            const bool eligible=q.text.size()>=6 && !f[S::Calendar] && !f[S::BreakWord] &&
                f[S::Context]>=5 && f[S::HanB] && !(f[S::TextGap]<-6.f && f[S::PathGap]<0) &&
                !(f[S::Rank]>3 && f[S::TextGap]<-2.f) && f[S::RankOdds]>=-4.5f && !travel;
            out << line.substr(0,i) << '\t' << encode(whole) << '\t' << off << '\t' << encode(q.b)
                << '\t' << encode(q.text) << '\t' << encode(q.replacement) << '\t' << encode(reading)
                << '\t' << eligible << '\t' << travel << '\t' << S::Odds(f);
            for (const float value:f) out << '\t' << value;
            out << '\n';
        }
    }
    CoUninitialize();
    return out.good()?0:7;
}
