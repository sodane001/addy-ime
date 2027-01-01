// Calibrate manually defined clues on the filtered Addy training corpus.
// Only aggregate counts are exported. No input sentence is retained.
#define NOMINMAX
#include <windows.h>
#include <array>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>
#include "Lexical138.h"

namespace {
namespace L = AddyLexical138;
using V = L::View;

std::wstring Wide(const std::string& bytes) {
    if (bytes.empty() || bytes.size()>1u<<20) throw std::runtime_error("bad training row");
    std::wstring result(bytes.size(),0);
    const int n=MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,bytes.data(),(int)bytes.size(),
                                    result.data(),(int)result.size());
    if (!n) throw std::runtime_error("bad UTF-8");
    result.resize(n);
    return result;
}

std::string Utf8(V s) {
    if (s.empty()) return {};
    std::string result(4*s.size(),0);
    const int n=WideCharToMultiByte(CP_UTF8,WC_ERR_INVALID_CHARS,s.data(),(int)s.size(),
                                    result.data(),(int)result.size(),nullptr,nullptr);
    if (!n) throw std::runtime_error("bad UTF-16");
    result.resize(n);
    return result;
}

struct Counts {
    unsigned hit{}, miss{};
    void Add(bool ok) { ++(ok ? hit : miss); }
};

constexpr size_t folds = 5;
std::array<Counts,std::size(L::kCues)> all{};
std::array<decltype(all),folds> held{};
struct Observation {
    bool correct;
    size_t fold;
    int need;
    struct Vote { uint16_t id; int value; };
    std::vector<Vote> votes;
};
std::vector<Observation> votes;
size_t occurrences{};

void Observe(V text, size_t offset, V word, V reading, size_t fold, bool joined=false) {
    if (word.empty()) return;
    const auto initial=joined ? word.back() : word.front();
    for (auto p=L::First(initial); p!=std::end(L::kStems) && p->initial==initial; ++p) {
        const auto& g=L::kGroups[p->group];
        const auto stem=L::Word(L::kForms[p->form].surface);
        const auto yomi=L::Word(g.reading), tail=L::Word(g.tail);
        const bool suffix=tail==L"S";
        if (joined) {
            if (!suffix || !L::Ends(word,stem) || !L::Ends(reading,yomi)) continue;
        } else if (!L::Starts(word,stem) || !L::Starts(reading,yomi) ||
                   word.substr(stem.size())!=reading.substr(yomi.size())) continue;
        const auto here=offset+(joined ? word.size()-stem.size() : 0);
        const auto l=text.substr(0,here), r=text.substr(here+stem.size());
        const bool verb=!suffix && tail!=L"C" && tail!=L"N";
        if (verb) {
            if (r.empty() || tail.find(r.front())==V::npos) continue;
        } else if (!joined && word!=stem) continue;
        if (suffix) {
            if (l.empty() || !L::IsNounChar(l.back()) || (!r.empty() && L::IsNounChar(r.front()))) continue;
            bool eligible=false;
            for (size_t i=g.first; i<g.first+g.count && !eligible; ++i) {
                auto prefix=l;
                eligible=L::RemoveStem(L::kForms[i],prefix);
            }
            if (!eligible) continue;
        } else if (tail!=L"C" && ((!l.empty() && L::IsNounChar(l.back())) ||
                                  (!r.empty() && L::IsNounChar(r.front())))) continue;
        ++occurrences;
        int high=0, second=0;
        size_t win=p->form;
        for (size_t i=g.first; i<g.first+g.count; ++i) {
            // Raw support, independent of any calibration bits in the table.
            const int s=L::Support(L::kForms[i],l,r,false,suffix);
            if (s>high) { second=high; high=s; win=i; }
            else second=std::max(second,s);
        }
        const auto& form=L::kForms[win];
        const auto spelling=L::Word(form.surface);
        const int need=std::max(second+4,verb ? 7 : !suffix && (stem.size()==1 || spelling.size()==1) ? 10 : 6);
        if (high<need) continue;
        const bool match=win==p->form;
        auto context=l;
        if (suffix && !L::RemoveStem(form,context)) continue;
        votes.push_back({match,fold,need,{}});
        for (size_t j=form.first; j<form.first+form.count; ++j) {
            if (suffix && (L::kCues[j].flags&1)) continue;
            const L::Form one{form.surface,static_cast<uint16_t>(j),1};
            const int s=L::Support(one,context,r);
            if (!s) continue;
            all[j].Add(match);
            held[fold][j].Add(match);
            votes.back().votes.push_back({static_cast<uint16_t>(j),s});
        }
    }
}

void Row(V row, size_t fold) {
    const size_t a=row.find(L'\t');
    const size_t b=row.find(L'\t',a+1);
    const size_t c=row.find(L'\t',b+1);
    if (a==V::npos || b==V::npos || c==V::npos || row.find(L'\t',c+1)!=V::npos)
        throw std::runtime_error("expected four columns in reads.tsv");
    const auto text=row.substr(0,a);
    if (text.size()>96 || a+1==b || b+1==c) return;
    auto tokens=row.substr(c+1);
    size_t offset=0;
    // Some rows have no complete alignment. Do not use partial words.
    std::vector<std::pair<V,V>> pairs;
    while (!tokens.empty()) {
        const auto end=tokens.find(L' ');
        const auto token=tokens.substr(0,end);
        if (!token.empty()) {
            const auto slash=token.rfind(L'/');
            if (slash==V::npos || !slash || slash+1==token.size()) return;
            V word=token.substr(0,slash);
            if (text.substr(offset,word.size())!=word) return;
            pairs.emplace_back(word,token.substr(slash+1));
            offset+=word.size();
        }
        if (end==V::npos) break;
        tokens.remove_prefix(end+1);
    }
    if (offset!=text.size()) return;
    offset=0;
    for (const auto& pair:pairs) {
        if (L::IsNounChar(pair.first.front())) Observe(text,offset,pair.first,pair.second,fold);
        if (pair.first.size()>1 && L::kSuffixes.find(pair.first.back())!=V::npos)
            Observe(text,offset,pair.first,pair.second,fold,true);
        offset+=pair.first.size();
    }
}

void Report() {
    Counts raw{},cross{};
    for (const auto& obs:votes) {
        raw.Add(obs.correct);
        // Score the held-out fifth using counts from the other four.
        std::vector<std::pair<uint16_t,int>> words;
        for (const auto& v:obs.votes) {
            const auto& out=held[obs.fold][v.id];
            const unsigned hit=all[v.id].hit-out.hit, miss=all[v.id].miss-out.miss;
            const int val=v.value-(hit < 99u*miss ? 6 : 0);
            if (val<=0) continue;
            auto id=L::kCues[v.id].word;
            auto old=std::find_if(words.begin(),words.end(),[&](const auto& e) {return e.first==id;});
            if (old==words.end()) words.emplace_back(id,val);
            else old->second=std::max(old->second,val);
        }
        std::sort(words.begin(),words.end(),[](const auto& a,const auto& b){return a.second>b.second;});
        int score=0;
        for (size_t k=0; k<words.size() && k<3; ++k)
            score+=k ? std::min(3,words[k].second) : words[k].second;
        if (score>=obs.need) cross.Add(obs.correct);
    }
    std::cout<<"aligned occurrences = "<<occurrences<<"\nraw hit/miss = "<<raw.hit<<"/"<<raw.miss
             <<"\nfive-fold hit/miss = "<<cross.hit<<"/"<<cross.miss<<"\n";
}

void Export(std::ostream& out) {
    out<<"# Aggregate disagreement counts from tools/quality/lex138_train.cpp\n"
          "# reading\ttail\tform\tcue\thits\tmisses\n";
    for (const auto& g:L::kGroups) {
        for (size_t i=g.first; i<g.first+g.count; ++i) {
            const auto& form=L::kForms[i];
            for (size_t j=form.first; j<form.first+form.count; ++j) {
                if (!all[j].miss) continue;
                const auto& cue=L::kCues[j];
                out<<Utf8(L::Word(g.reading))<<'\t'<<Utf8(L::Word(g.tail))<<'\t'<<Utf8(L::Word(form.surface))<<'\t';
                if (cue.role) out<<Utf8(L::kRoles[cue.role])<<':';
                for (unsigned i=0; i<4; ++i) if (cue.flags&(1u<<i)) out<<"<>~!"[i];
                if (cue.flags&32) out<<'+';
                out<<Utf8(L::Word(cue.word))<<'\t'<<all[j].hit<<'\t'<<all[j].miss<<'\n';
            }
        }
    }
}
} // namespace

int wmain(int argc,wchar_t** argv) {
    if (argc!=3) {
        std::cerr<<"usage: lex138_train <training/reads.tsv> <lex_calibration.tsv>\n";
        return 2;
    }
    try {
        std::ifstream in(std::filesystem::path(argv[1]),std::ios::binary);
        if (!in) throw std::runtime_error("cannot open training input");
        std::string line;
        size_t lines=0;
        while (std::getline(in,line)) {
            if (!line.empty() && line.back()=='\r') line.pop_back();
            Row(Wide(line),lines++%folds);
        }
        if (in.bad() || !occurrences || votes.empty()) throw std::runtime_error("incomplete training input");
        std::cout<<"corpus rows = "<<lines<<"\n";
        Report();
        std::ofstream out(std::filesystem::path(argv[2]),std::ios::binary);
        out.exceptions(std::ios::failbit|std::ios::badbit);
        Export(out);
        out.close();
        return 0;
    } catch (const std::exception& e) {
        std::cerr<<e.what()<<'\n';
        return 1;
    }
}
