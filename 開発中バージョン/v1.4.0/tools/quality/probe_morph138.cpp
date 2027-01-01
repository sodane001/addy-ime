// Offline ablation. Cache the analysis by the entire reading and surface.
// The product computes the same summary only for close candidate pairs.
#include "../IsolatedTest.h"
#define private public
#include "Dictionary.h"
#undef private
#undef SHGetFolderPathW
#include "Morph138.h"
#include <fstream>
#include <iostream>
#include <sstream>
#include <map>

static std::wstring decode(const std::string& s) {
    const int n=MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,s.data(),(int)s.size(),nullptr,0);
    std::wstring x(n,0);
    MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,s.data(),(int)s.size(),x.data(),n);
    return x;
}
int wmain(int argc,wchar_t** argv) {
    if (argc<4 || argc%2!=0) return 1;
    namespace M=AddyMorph138;
    DictionaryEngine engine;
    const std::wstring path=std::wstring(argv[1])+L"\\";
    if (!engine.OpenMappedDictsFromPaths(path+L"addy_dict.bin",path+L"addy_en.bin",path+L"addy_net.bin",
        path+L"addy_extra.bin",path+L"addy_lm.bin",path+L"addy_stat.bin") || !engine._mappedStat.IsOpen()) return 2;
    std::map<std::pair<std::wstring,std::wstring>,std::vector<StatWord>> cache;
    for (int k=2;k<argc;k+=2) {
        std::ifstream src(argv[k],std::ios::binary);
        std::ofstream out(argv[k+1],std::ios::binary);
        if (!src || !out) return 3;
        std::string line;
        size_t count=0;
        while (std::getline(src,line)) {
            std::istringstream row(line);
            std::string kana,x,y;
            size_t h=0,t=0;
            if (!(row>>h>>t) || row.get()!='\t' || !std::getline(row,kana,'\t') ||
                !std::getline(row,x,'\t') || !std::getline(row,y)) return 4;
            const auto r=decode(kana);
            const auto read=[&](const std::wstring& s) {
                auto it=cache.try_emplace(std::make_pair(r,s));
                if (it.second) {
                    StatLattice lattice;
                    if (engine.BuildStat(r,lattice,false)) it.first->second=M::Words(lattice,r.size(),s);
                }
                return M::Describe(engine._mappedStat,r,s,h,t,it.first->second);
            };
            const auto f=M::Compare(read(decode(x)),read(decode(y)));
            out.write(reinterpret_cast<const char*>(f.data()),sizeof(f));
            ++count;
        }
        if (!out.good()) return 5;
        std::cout << count << " pairs, " << cache.size() << " forms, " << M::PairCount << " features\n";
    }
    return 0;
}
