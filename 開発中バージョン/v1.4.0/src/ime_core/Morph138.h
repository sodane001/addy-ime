#pragma once
#include "StatEngine.h"
#include <array>
#include <cmath>

// Summarize the words that overlap the actual edit, rather than assigning
// a single part of speech to the full phrase, which might end in a particle.
// No word id, character code or phrase-specific constant enters the score.
namespace AddyMorph138 {
using Map=MappedStatDict;
using View=std::wstring_view;
enum Index {
    Tokens, Changed, Group, FinalGroup, WordCost, PeakCost, Length, Reading,
    Prefix, Suffix, Noun, Verb, Name, Person, Function, Number, Script, Literal,
    Open, Close, Common, Rival, Count
};
using Features=std::array<float,Count>;

// Force each spelling through the same lattice, including the current
// first candidate. A previous commit must not affect path tie-breaking.
struct Clause {
    StatLattice lattice;
    std::vector<StatWord> first;
    bool ready=false;
};
inline std::vector<StatWord> Words(const StatLattice& lattice,size_t size,View text) {
    StatResult path;
    if (lattice.ConstrainedCost(0,size,text,&path)>=StatLattice::kInf) return {};
    return std::move(path.words);
}

inline Features Describe(const Map& dict,const std::wstring& reading,View text,
                         size_t prefix,size_t suffix,const std::vector<StatWord>& words) {
    Features f{};
    if (words.empty() || prefix>=text.size() || suffix>=text.size()-prefix) return f;
    f[Tokens]=float(words.size());
    const size_t stop=text.size()-suffix;
    size_t start=0;
    for (const auto& w:words) {
        const size_t begin=start;
        start+=w.surface.size();
        if (start<=prefix || begin>=stop) continue;
        if (w.end>reading.size() || w.end<=w.start) return {};
        const auto g=dict.GroupOf(w.lid);
        const auto kana=reading.substr(w.start,w.end-w.start);
        if (!f[Changed]) f[Group]=float(g);
        ++f[Changed];
        f[FinalGroup]=float(g);
        f[WordCost]+=float(w.wcost);
        f[PeakCost]=std::max(f[PeakCost],float(w.wcost));
        f[Length]=std::max(f[Length],float(w.surface.size()));
        f[Reading]=std::max(f[Reading],float(kana.size()));
        if (begin<prefix) f[Prefix]=float(prefix-begin);
        if (start>stop) f[Suffix]=float(start-stop);
        if (g==Map::G_NOUN || g==Map::G_SAHEN || g==Map::G_NA_ADJ || g==Map::G_ADV_NOUN) ++f[Noun];
        if (g==Map::G_VERB || g==Map::G_VERB_DEP || g==Map::G_ADJ) ++f[Verb];
        if (g==Map::G_PROPER) ++f[Name];
        if (w.lid>=Map::kIdPerson && w.lid<=Map::kIdPersonLast) ++f[Person];
        if (g==Map::G_PARTICLE || g==Map::G_AUX || g==Map::G_NOUN_SUFFIX ||
            g==Map::G_PREFIX || g==Map::G_VERB_SUFFIX || g==Map::G_ADJ_SUFFIX) ++f[Function];
        if (g==Map::G_NUMBER || g==Map::G_SYMBOL) ++f[Number];
        if (kana==w.surface) ++f[Literal];
        for (wchar_t c:w.surface) if (c>=L'一' && c<=L'鿿') ++f[Script];
        f[Open]+=begin==0;
        f[Close]+=start==text.size();
        uint32_t n=0;
        const auto* tokens=dict.Lookup(kana,n);
        int best=1<<20,other=1<<20;
        for (uint32_t i=0;tokens && i<n;++i) {
            const auto& z=tokens[i];
            if (dict.GroupOf(z.lid)!=g) continue;
            if (dict.Surface(z)==w.surface) best=std::min(best,int(z.cost));
            else other=std::min(other,int(z.cost));
        }
        if (best<1<<20 && other<1<<20) {
            ++f[Rival];
            f[Common]+=float(std::clamp(other-best,-6000,6000));
        }
    }
    if (f[Changed]) f[WordCost]/=f[Changed];
    return f;
}
constexpr size_t PairCount=2*Count+9;
using Pair=std::array<float,PairCount>;
// A frequent one-kana noun can look compelling by itself, even when
// replacing the last character of a registered kanji compound would
// leave it stranded (e.g. 充電 + 気). A real noun suffix, such as 番
// in 第四番, is allowed, as are two attested alternative compounds.
inline bool DetachesNoun(const Pair& x) {
    return x[Tokens]>0.f && x[Tokens+Count]>x[Tokens] &&
           x[Changed]==1.f && x[Noun]==1.f && x[Length]>=3.f &&
           x[Script]==x[Length] && x[Prefix]>=2.f && !x[Suffix] &&
           x[Changed+Count]==1.f && x[Group+Count]==float(Map::G_NOUN) &&
           x[Length+Count]==1.f && x[Reading+Count]==1.f;
}
inline Pair Compare(const Features& a,const Features& b) {
    Pair x{};
    std::copy(a.begin(),a.end(),x.begin());
    std::copy(b.begin(),b.end(),x.begin()+Count);
    size_t i=2*Count;
    for (auto k:{Tokens,Changed,WordCost,PeakCost,Length,Reading,Script,Common}) x[i++]=b[k]-a[k];
    x[i]=a[Group]>0.f && a[Group]==b[Group] && a[FinalGroup]==b[FinalGroup];
    return x;
}
} // namespace AddyMorph138
