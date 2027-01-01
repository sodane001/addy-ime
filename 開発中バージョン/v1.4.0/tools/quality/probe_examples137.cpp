// Append scores of the usage examples to the development probe, in row order.
#define NOMINMAX
#include "Examples137.h"
#include <fstream>
#include <sstream>
#include <iomanip>
static std::wstring decode(const std::string& s) {
    int n=MultiByteToWideChar(CP_UTF8,0,s.data(),(int)s.size(),nullptr,0);
    std::wstring w(n,0);
    MultiByteToWideChar(CP_UTF8,0,s.data(),(int)s.size(),w.data(),n);
    return w;
}
int wmain(int argc,wchar_t** argv) {
    if (argc!=4) return 1;
    AddyExamples137 examples;
    if(!examples.Open(argv[1])) return 2;
    std::ifstream in(argv[2],std::ios::binary);
    std::ofstream out(argv[3],std::ios::binary);
    if (!in || !out) return 3;
    std::string line;
    out<<std::fixed<<std::setprecision(5);
    while (std::getline(in,line)) {
        std::istringstream row(line);
        std::string field;
        for (int j=0;j<5;++j) std::getline(row,field,'\t');
        const auto text=decode(field);
        std::getline(row,field,'\t');
        const auto alt=decode(field);
        float v=0,head=0,tail=0;
        for (int j=0;j<7;++j) if (!(row>>v)) return 4;
        if (!(row>>head>>tail) || head<0 || tail<0) return 4;
        const auto x=examples.Compare(text,alt,(size_t)head,(size_t)tail);
        for (size_t i=0;i<x.size();++i) out<<(i?"\t":"")<<x[i];
        out<<'\n';
    }
    return out.good()?0:5;
}
