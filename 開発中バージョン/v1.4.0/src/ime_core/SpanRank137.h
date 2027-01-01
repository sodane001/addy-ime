#pragma once
#include "ContextModel.h"
#include "SpellingCues.h"
#include "Examples137.h"

// v1.3.7. All features describe relationships, not word identities.
// The gate never supplies a spelling. It sees the alternatives already
// proposed for this reading by the normal conversion process.
namespace AddySpan137 {
using View = std::wstring_view;
using Sentence = AddyContextModel::Sentence;
enum Feature {
    Rank, HintA, HintB, SizeA, SizeB, Reading, Context,
    Prefix, Suffix, InnerL, InnerR, WidthA, WidthB, HanA,
    HanB, LiteralA, LiteralB, KanaA, KanaB, Adjacent, LeftBoundary,
    RightBoundary, PrevParticle, NextParticle, CopyA, CopyB, ClauseCostA, ClauseCostB,
    PathGap, AltPath, OriginalPath, RankOdds, RankValid, TextGap, AloneGap,
    ContextGap, LocalGap, EndingGap, TotalGap, ContextOdds, OwnOdds, Context134,
    Prior134, Support134, Peak134, Two134, Edge134, Linked134, Both134,
    CueWords, CueGlyphs, CueTogether, CueAdjacent, CueCountA, CueCountB, CueContext,
    Blank, Echo, Calendar, BreakWord, Common, FreqA, FreqB,
    ScoreA, ScoreB, Margin, Frequency, Contrast, Extra, ExtraA,
    ExtraB, ExtraMargin, ExtraPrior, ExtraContrast, Strongest, Weakest, CountGap,
    ExampleSupportA, ExampleSupportB, ExampleSupportDiff, ExampleLeftA,
    ExampleLeftB, ExampleLeftDiff, ExampleRightA, ExampleRightB,
    ExampleRightDiff, ExampleNearA, ExampleNearB, ExampleNearDiff,
    ExampleOverlapA, ExampleOverlapB, ExampleOverlapDiff, ExampleGramA,
    ExampleGramB, ExampleGramDiff, ExamplePeakA, ExamplePeakB,
    ExamplePeakDiff, ExampleNextA, ExampleNextB, ExampleNextDiff,
    ExampleWeightA, ExampleWeightB, ExampleWeightDiff, ExampleStrongA,
    ExampleStrongB, ExampleStrongDiff, ExampleBothA, ExampleBothB,
    ExampleBothDiff, ExampleLength, ExampleLog, Count
};
using Features = std::array<float,Count>;
inline bool Han(wchar_t c) { return (c >= 0x4e00 && c <= 0x9fff) || c == L'々'; }
inline bool Kana(wchar_t c) { return L'ァ' <= c && c <= L'ヺ'; }
inline bool Particle(wchar_t c) {
    return c && View(L"をがはにのでもとへや").find(c) != View::npos;
}
inline bool Plain(View text) {
    for (wchar_t c : text)
        if (!(Han(c) || (c >= L'ぁ' && c <= L'ゖ') || Kana(c) || c == L'ー')) return false;
    return !text.empty();
}
inline bool Shape(View a, View b, size_t before, size_t after, Features& f) {
    const size_t common = std::min(a.size(), b.size());
    size_t h = 0, t = 0;
    while (h < common && a[h] == b[h]) ++h;
    while (t + h < common && a[a.size()-1-t] == b[b.size()-1-t]) ++t;
    if (h + t == common || before + after + h + t < 2) return false;
    const View x = a.substr(h, a.size()-h-t), y = b.substr(h, b.size()-h-t);
    if (x.size()>5 || y.size()>5) return false;
    f[HanA] = (float)std::count_if(x.begin(), x.end(), Han);
    f[HanB] = (float)std::count_if(y.begin(), y.end(), Han);
    f[KanaA] = (float)std::count_if(x.begin(), x.end(), Kana);
    f[KanaB] = (float)std::count_if(y.begin(), y.end(), Kana);
    if (!(f[HanA] || f[HanB] || f[KanaA] || f[KanaB])) return false;
    f[Context] = float(before + after + h + t);
    f[Prefix] = float(before+h); f[Suffix] = float(after+t);
    f[InnerL] = float(h); f[InnerR] = float(t);
    f[WidthA] = float(x.size()); f[WidthB] = float(y.size());
    return true;
}

inline void Boundaries(View text, View alt, Features& f) {
    const size_t h = (size_t)f[Prefix], t = (size_t)f[Suffix];
    const View left = text.substr(0,h), right = text.substr(text.size()-t);
    const View x = text.substr(h,text.size()-h-t), y = alt.substr(h,alt.size()-h-t);
    const wchar_t l = h ? left.back() : 0, r = t ? right.front() : 0;
    f[Adjacent] = float(Han(l)+Han(r));
    f[LeftBoundary] = !l || (!Han(l) && !Kana(l));
    f[RightBoundary] = !r || (!Han(r) && !Kana(r));
    f[PrevParticle] = Particle(l); f[NextParticle] = Particle(r);
    f[CopyA] = left.find(x)!=View::npos || right.find(x)!=View::npos;
    f[CopyB] = left.find(y)!=View::npos || right.find(y)!=View::npos;
    f[Echo] = f[CopyB]-f[CopyA];
    f[Calendar] = !h && (Sentence::CalendarStart(text) || Sentence::CalendarStart(alt));
    f[Common] = f[WidthA] == f[WidthB] && f[WidthA] == f[HanA] && f[WidthB] == f[HanB];
}

inline void Neural(Sentence& ctx, View alt, Features& f) {
    const auto base = ctx.Original();
    const size_t h = (size_t)f[Prefix], t = (size_t)f[Suffix];
    const size_t width = alt.size()-h-t;
    Sentence::Scores main, extra;
    const bool hit = ctx.Span(h,t,alt.substr(h,width),main);
    f[Blank] = !hit;
    f[FreqA] = main.logFirst; f[FreqB] = main.logSecond;
    f[ScoreA] = main.first; f[ScoreB] = main.second;
    f[Margin] = main.Margin();
    f[Frequency] = main.logSecond-main.logFirst;
    f[Contrast] = f[Margin] + .4f*f[Frequency];
    // When a glyph is common to two compounds, also mask the complete
    // compound. Keep the most reliably attested expansion.
    float best = 0.f;
    size_t left = 0, right = 0;
    while (left < h && left < 2 && Han(base[h-left-1])) ++left;
    while (right < t && right < 2 && Han(base[base.size()-t+right])) ++right;
    for (size_t i=0; i<=left; ++i) for (size_t j=0; j<=right; ++j) {
        if (!i && !j) continue;
        Sentence::Scores q;
        if (!ctx.Span(h-i,t-j,alt.substr(h-i,width+i+j),q)) continue;
        const float support = std::min(q.logFirst,q.logSecond);
        if (support > best) {
            extra=q; best=support; f[Extra]=float(i+j);
        }
    }
    f[ExtraA]=extra.first; f[ExtraB]=extra.second;
    f[ExtraMargin]=extra.Margin(); f[ExtraPrior]=extra.logSecond-extra.logFirst;
    f[ExtraContrast]=f[ExtraMargin]+.4f*f[ExtraPrior];
    f[Strongest]=std::max(f[Margin],f[ExtraMargin]);
    f[Weakest]=std::min(f[Margin],f[ExtraMargin]);
    f[CountGap]=f[Contrast]+f[ExtraContrast];
}
struct Node {
    uint8_t feature, skip;
    float value;
};
#include "SpanGate137.inc"
inline float Odds(const Features& f) {
    float score=0.f;
    for (const auto root:Roots) {
        const Node* p=Nodes+root;
        while (p->feature!=255) p+=f[p->feature]<=p->value ? 1 : p->skip;
        score+=p->value;
    }
    return score;
}
#ifdef ADDY_PROBE_137
struct Record {
    std::wstring text, replacement, a, b;
    Features f;
};
inline std::vector<Record> records;
#endif
} // namespace AddySpan137
