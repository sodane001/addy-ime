// Score candidate pairs with the same quantized tables and CPU code as
// the user-facing engine. No loader for user settings, no OS dictionary.
#define NOMINMAX
#include "Glyph138.h"
#include <fstream>
#include <sstream>
#include <iostream>
#include <memory>

static std::wstring decode(const std::string& s) {
    const int n=MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,s.data(),(int)s.size(),nullptr,0);
    std::wstring x(n,0);
    MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,s.data(),(int)s.size(),x.data(),n);
    return x;
}
int wmain(int argc,wchar_t** argv) {
    if (argc<4 || argc>5) return 1;
    namespace G=AddyGlyph138;
    AddyContextModel model;
    if (!model.OpenGlyph(argv[1])) return 2;
    std::ifstream src(argv[2],std::ios::binary);
    std::ofstream out(argv[3],std::ios::binary);
    if (!src || !out) return 3;
    const bool edges=argc==4 || std::wstring_view(argv[4])!=L"center";
    AddyContextModel::Workspace work;
    std::wstring cached;
    std::unique_ptr<G::Sentence> base;
    std::string line;
    size_t n=0,valid=0;
    while (std::getline(src,line)) {
        std::istringstream row(line);
        std::string a,b;
        size_t left=0,right=0;
        if (!(row>>left>>right) || row.get()!='\t' || !std::getline(row,a,'\t') || !std::getline(row,b)) return 4;
        const auto x=decode(a),y=decode(b);
        if (x.size()<=left+right || y.size()<=left+right) return 5;
        if (cached!=x || !base) {
            cached=x;
            base=std::make_unique<G::Sentence>(model,cached,work);
        }
        G::Sentence other(model,y,work);
        const auto f=G::Compare(*base,other,left,right,edges);
        valid+=f[G::Valid]>0.f;
        out.write(reinterpret_cast<const char*>(f.data()),sizeof(f));
        ++n;
    }
    std::cout << n << " rows, " << valid << " valid, " << G::Count << " features\n";
    return out.good()?0:6;
}
