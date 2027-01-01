#pragma once
#include "SpanRank137.h"
#include "Semantic138.h"
#include "Glyph138.h"
#include "Morph138.h"

// The new model shares the existing reading, path and user-preference
// guards. There is no vocabulary or sentence identity in the classifier.
namespace AddyRank138 {
namespace S=AddySpan137;
namespace G=AddyGlyph138;
using Semantic=AddySemantic138;
constexpr size_t ExtendedBegin=S::Count;
constexpr size_t BaseBegin=ExtendedBegin+Semantic::Count;
constexpr size_t GlyphBegin=BaseBegin+Semantic::Count;
constexpr size_t HasLeft=GlyphBegin+G::Count;
constexpr size_t MorphBegin=HasLeft+1;
constexpr size_t Count=MorphBegin+AddyMorph138::PairCount;
using Features=std::array<float,Count>;
struct Node { uint8_t feature,skip; float value; };
struct Range { uint16_t first,end; };
#include "Rank138.inc"

// A valid table from a different training run can still produce different
// scores. Do not combine it with classifiers fitted to another revision.
inline bool Available(const Semantic& semantic,const AddyContextModel& glyph) {
    return semantic.IsOpen() && semantic.PayloadCrc()==SemanticCrc &&
           (!Letters || (glyph.IsOpen() && glyph.PayloadCrc()==GlyphCrc));
}

// A word vector can favor a related but unintended word. When the path
// through the dictionary and the surrounding text both strongly prefer
// the original kanji, require additional log-odds to replace it.
inline int Protection(const S::Features& f) {
    if (f[S::PathGap]>=0.f) return 0;
    // The caller checks the previous model as a second opinion. Preserve
    // established kana spellings when the two sources agree, especially
    // full katakana names and mixed-script terms. A sufficiently strong
    // improvement can still win, and alternatives stay selectable.
    if (f[S::KanaA]>=2.f && f[S::HanB]>=2.f) return 170;
    if (!f[S::HanA])
        return f[S::PathGap]<-2000.f && f[S::RankOdds]<0.f && f[S::TextGap]<0.f ? 155 : 0;
    if ((f[S::KanaA]>0.f)!=(f[S::KanaB]>0.f)) return 180;
    const bool otherPath=f[S::PathGap]<-1200.f;
    const bool weak=otherPath && f[S::RankOdds]<0.f && f[S::TextGap]<1.f;
    const bool conflict=f[S::TextGap]<-1.5f && f[S::ContextOdds]<0.f &&
                        (f[S::RankOdds]<0.f || otherPath);
    return (weak?35:0)+(conflict?155:0);
}

template<size_t N>
inline float Evaluate(const Features& f,const Range (&models)[N]) {
    float score=0.f;
    for (auto range:models) {
        float sum=0.f;
        for (size_t i=range.first;i<range.end;++i) {
            auto* p=Trees+Starts[i];
            while (p->feature!=255) p+=f[p->feature]<=p->value?1:p->skip;
            sum+=p->value;
        }
        score+=sum;
    }
    return score/float(N);
}
inline float LogOdds(const Features& f) {
    if (f[HasLeft]==2.f) return Evaluate(f,Surface);
    return f[HasLeft]?Evaluate(f,Left):Evaluate(f,Whole);
}
inline float Odds(const S::Features& base, const Semantic& vectors, G::Sentence& first,
                  G::Sentence& other, unsigned context, const AddyMorph138::Pair& morphology) {
    Features f{};
    std::copy(base.begin(),base.end(),f.begin());
    f[HasLeft]=float(context);
    const auto a=first.Original(),b=other.Original();
    const size_t h=size_t(base[S::Prefix]),t=size_t(base[S::Suffix]);
    if constexpr (Extended) {
        const auto e=vectors.Compare(a,b,h,t,true);
        std::copy(e.begin(),e.end(),f.begin()+ExtendedBegin);
    }
    if constexpr (RootsOnly) {
        const auto e=vectors.Compare(a,b,h,t,false);
        std::copy(e.begin(),e.end(),f.begin()+BaseBegin);
    }
    if constexpr (Letters) {
        const auto g=G::Compare(first,other,h,t,Edges);
        std::copy(g.begin(),g.end(),f.begin()+GlyphBegin);
    }
    if constexpr (Morph) {
        std::copy(morphology.begin(),morphology.end(),f.begin()+MorphBegin);
    }
    return LogOdds(f);
}
} // namespace AddyRank138
