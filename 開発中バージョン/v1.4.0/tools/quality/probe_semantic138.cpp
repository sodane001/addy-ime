// Apply the very same integer-vector comparisons as the shipping engine.
// Input rows have shared prefix/suffix lengths and the two complete texts.
#define NOMINMAX
#include "Semantic138.h"
#include <fstream>
#include <sstream>
#include <iostream>

static std::wstring decode(const std::string& s) {
    const int n=MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,s.data(),(int)s.size(),nullptr,0);
    std::wstring x(n,0);
    MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,s.data(),(int)s.size(),x.data(),n);
    return x;
}
int wmain(int argc,wchar_t** argv) {
    if (argc!=4) return 1;
    AddySemantic138 table;
    if (!table.Open(argv[1])) return 2;
    std::ifstream src(argv[2],std::ios::binary);
    std::ofstream out(argv[3],std::ios::binary);
    if (!src || !out) return 3;
    std::string line;
    size_t n=0;
    while (std::getline(src,line)) {
        std::istringstream row(line);
        std::string a,b;
        size_t left=0,right=0;
        if (!(row>>left>>right) || row.get()!='\t' || !std::getline(row,a,'\t') || !std::getline(row,b)) return 4;
        const auto x=decode(a),y=decode(b);
        if (x.size()<=left+right || y.size()<=left+right) return 5;
        for (bool extend : {true,false}) {
            const auto f=table.Compare(x,y,left,right,extend);
            out.write(reinterpret_cast<const char*>(f.data()),sizeof(f));
        }
        ++n;
    }
    std::cout << n << " rows, " << 2*AddySemantic138::Count << " features\n";
    return out.good()?0:6;
}
