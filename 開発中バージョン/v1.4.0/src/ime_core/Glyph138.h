#pragma once
#include "ContextModel.h"

// Predict each changed character while hiding just that character. A two-
// kanji word is tested twice, once in each direction. The shared letters
// immediately outside the edit can optionally be checked for consistency.
namespace AddyGlyph138 {
using View = std::wstring_view;
using Sentence = AddyContextModel::Sentence;
enum Index {
    Valid, MeanA, MeanB, MeanDiff, LowA, LowB, LowDiff,
    TotalDiff, StartDiff, EndDiff, FrequencyDiff, Adjusted, LowAdjusted,
    Before, After, Boundary, Combined, Count
};
using Features = std::array<float,Count>;
struct Stats {
    float sum=0, low=1e6f, freq=0, start=0, end=0, before=0, after=0;
    bool prev=false, next=false;
};
inline bool Score(Sentence& s, size_t h, size_t t, Stats& x, bool boundary) {
    const size_t end=s.Original().size()-t;
    float v=0.f, prior=0.f;
    for (size_t i=h; i<end; ++i) {
        if (!s.Glyph(i,v,prior)) return false;
        if (i==h) x.start=v;
        x.end=v;
        x.sum+=v;
        x.freq+=prior;
        x.low=std::min(x.low,v);
    }
    if (boundary) {
        if (h) x.prev=s.Glyph(h-1,x.before,prior);
        if (t) x.next=s.Glyph(end,x.after,prior);
    }
    return true;
}
inline Features Compare(Sentence& base, Sentence& alt, size_t h, size_t t, bool boundary) {
    Features f{};
    const size_t na=base.Original().size(), nb=alt.Original().size();
    if (h>=std::min(na,nb) || t>=std::min(na,nb)-h || std::max(na,nb)-h-t>5) return f;
    const float a=float(na-h-t), b=float(nb-h-t);
    Stats x,y;
    if (a==1.f && b==1.f && !boundary) {
        Sentence::Scores pair;
        if (!base.Span(h,t,alt.Original().substr(h,1),pair)) return f;
        x.low=x.start=x.end=x.sum=pair.first;
        y.low=y.start=y.end=y.sum=pair.second;
        x.freq=pair.logFirst;
        y.freq=pair.logSecond;
    } else if (!Score(base,h,t,x,boundary) || !Score(alt,h,t,y,boundary)) return f;
    f[Valid]=1.f;
    f[MeanA]=x.sum/a; f[MeanB]=y.sum/b;
    f[MeanDiff]=f[MeanB]-f[MeanA];
    f[LowA]=x.low; f[LowB]=y.low; f[LowDiff]=y.low-x.low;
    // The student uses a small self-normalization penalty around log Z = 12.
    f[TotalDiff]=(y.sum-x.sum)-12.f*(b-a);
    f[StartDiff]=y.start-x.start;
    f[EndDiff]=y.end-x.end;
    f[FrequencyDiff]=y.freq/b-x.freq/a;
    f[Adjusted]=f[MeanDiff]-.45f*f[FrequencyDiff];
    f[LowAdjusted]=f[LowDiff]-.45f*f[FrequencyDiff];
    if (boundary) {
        if (x.prev && y.prev) f[Before]=y.before-x.before;
        if (x.next && y.next) f[After]=y.after-x.after;
        f[Boundary]=f[Before]+f[After];
        f[Combined]=f[MeanDiff]+.5f*f[Boundary];
    }
    return f;
}
} // namespace AddyGlyph138
