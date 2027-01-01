#pragma once
#include "ModelChecksum.h"
#include <windows.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <string>
#include <string_view>

// A read-only lexicon of normalized word vectors. Each query compares two
// spellings already present in the conversion lattice. A vector is evidence
// about the topic, never a source of candidates, word readings or user data.
class AddySemantic138 {
    using View = std::wstring_view;
    struct Header {
        char magic[4];
        uint32_t version, count, dimension, removed, reserved, size, crc;
    };
    struct Entry {
        wchar_t text[6];
        uint16_t length, logRank;
        View Name() const { return {text,length}; }
        float Rank() const { return float(logRank)*(1.f/1024.f); }
    };
    static_assert(sizeof(Header)==32 && sizeof(Entry)==16, "ADSV layout");
    HANDLE file_=INVALID_HANDLE_VALUE, mapping_=nullptr;
    const uint8_t* begin_=nullptr;
    const uint32_t* first_=nullptr;
    const Entry* words_=nullptr;
    const int8_t* values_=nullptr;
    const uint16_t* norms_=nullptr;
    size_t dim_=0;
    uint32_t crc_=0;

    static uint32_t Crc(const uint8_t* p,size_t n) {
        return AddyModelFile::Crc32(p,n);
    }
    bool Bind(size_t length) {
        Header h;
        std::memcpy(&h,begin_,sizeof(h));
        const bool packed=h.version==2;
        const uint64_t stride=packed?h.dimension/2+2:h.dimension;
        if (std::memcmp(h.magic,"ADSV",4) || (!packed && h.version!=1) || h.reserved ||
            !h.count || h.count>500000 || h.dimension<16 || h.dimension>300 ||
            h.dimension%4 || h.removed>300-h.dimension ||
            sizeof(Header)+uint64_t(h.size)!=length ||
            65537ull*4+(sizeof(Entry)+stride)*h.count!=h.size ||
            Crc(begin_+sizeof(Header),h.size)!=h.crc) return false;
        first_=reinterpret_cast<const uint32_t*>(begin_+sizeof(Header));
        words_=reinterpret_cast<const Entry*>(first_+65537);
        values_=reinterpret_cast<const int8_t*>(words_+h.count);
        if (packed) {
            norms_=reinterpret_cast<const uint16_t*>(values_);
            values_=reinterpret_cast<const int8_t*>(norms_+h.count);
        }
        if (first_[0] || first_[65536]!=h.count) return false;
        for (size_t c=0;c<65536;++c) {
            if (first_[c]>first_[c+1] || first_[c+1]>h.count) return false;
            View last;
            for (size_t i=first_[c];i<first_[c+1];++i) {
                const auto& e=words_[i];
                if (packed && (!norms_[i] || norms_[i]>64*h.dimension)) return false;
                if (!e.length || e.length>6 || e.text[0]!=c || e.Name()<=last ||
                    !e.logRank || e.logRank>16384) return false;
                last=e.Name();
            }
        }
        dim_=h.dimension;
        crc_=h.crc;
        return true;
    }
    const Entry* Find(View text) const {
        if (text.empty() || text.size()>6) return nullptr;
        const size_t start=text.front();
        const auto* end=words_+first_[start+1];
        const auto* p=std::lower_bound(words_+first_[start],end,text,
                          [](const Entry& e,View s){return e.Name()<s;});
        return p!=end && p->Name()==text ? p : nullptr;
    }
    float Similar(const Entry* a,const Entry* b) const {
        if (norms_) {
            const size_t i=a-words_,j=b-words_;
            const auto* u=reinterpret_cast<const uint8_t*>(values_)+i*(dim_/2);
            const auto* v=reinterpret_cast<const uint8_t*>(values_)+j*(dim_/2);
            int dot=0;
            for (size_t k=0;k<dim_/2;++k)
                dot+=((u[k]&15)-8)*((v[k]&15)-8)+((u[k]>>4)-8)*((v[k]>>4)-8);
            return float(dot)/std::sqrt(float(norms_[i])*float(norms_[j]));
        }
        const int8_t* u=values_+(a-words_)*dim_;
        const int8_t* v=values_+(b-words_)*dim_;
        int dot=0;
        for (size_t i=0;i<dim_;++i) dot+=int(u[i])*int(v[i]);
        return float(dot)*(1.f/(220*220));
    }
    static bool Han(wchar_t c) { return (L'一'<=c && c<=L'鿿') || c==L'々'; }
    static bool Kata(wchar_t c) { return (L'ァ'<=c && c<=L'ヺ') || c==L'ー'; }
    static bool Content(wchar_t c) { return Han(c)||Kata(c); }
    static bool Hira(wchar_t c) { return L'ぁ'<=c && c<=L'ゖ'; }
    static bool IsWord(View w) {
        return !w.empty() && std::any_of(w.begin(),w.end(),Content);
    }
    static View Endings(wchar_t first,wchar_t next) {
        if (first==L'っ' && (next==L'た'||next==L'て')) return L"るうつ";
        if (first==L'い' && (next==L'た'||next==L'て')) return L"く";
        if (first==L'い' && (next==L'だ'||next==L'で')) return L"ぐ";
        if (first==L'ん' && (next==L'だ'||next==L'で')) return L"むぶぬ";
        if (first==L'か' || first==L'き' || first==L'け') return L"く";
        if (first==L'が' || first==L'ぎ' || first==L'げ') return L"ぐ";
        if (first==L'さ' || first==L'し' || first==L'せ') return L"す";
        if (first==L'ら' || first==L'り' || first==L'れ' || first==L'ろ') return L"る";
        if (first==L'わ' || first==L'い' || first==L'え') return L"う";
        if (first==L'ま' || first==L'み' || first==L'め') return L"むる";
        if (first==L'ば' || first==L'び' || first==L'べ') return L"ぶ";
        if (first==L'た' || first==L'て' || first==L'な' || first==L'よ') return L"る";
        return {};
    }
    struct Match {
        const Entry *a=nullptr, *b=nullptr;
        size_t left=0,right=0;
        float quality=-1e6f;
        bool inflected=false;
    };
    // For an edit involving one character of a compound, prefer a common
    // extension on *both* sides. E.g. compare 視線 vs 支線 as complete units.
    // Inflection is used only for retrieving vectors, never for rewriting.
    Match Select(View text,View alt,size_t head,size_t tail,bool extend) const {
        const size_t na=text.size()-head-tail,nb=alt.size()-head-tail;
        const size_t len=std::max(na,nb);
        Match best;
        const auto consider=[&](View x, View y, size_t i, size_t j, bool verb) {
            const auto* a=Find(x);
            const auto* b=Find(y);
            if ((!a && !b) || a==b) return;
            const float cost=std::max(a?a->Rank():0.f,b?b->Rank():0.f);
            const float score=(a&&b?12.f:0.f)+float(i+j)*1.5f + (verb?1.05f:0.f) - .32f*cost;
            if (score>best.quality) best={a,b,i,j,score,verb};
        };
        const auto left=text.substr(0,head),right=text.substr(text.size()-tail);
        size_t l=0,r=0;
        if (extend) {
            while (l<head && l<3 && Content(left[head-l-1])) ++l;
            while (r<tail && r<3 && Content(right[r])) ++r;
        }
        for (size_t i=0;i<=l;++i) {
            for (size_t j=0;j<=r && i+j+len<=6;++j) {
                consider(text.substr(head-i,i+na+j),alt.substr(head-i,i+nb+j),i,j,false);
            }
            if (!extend || r || right.empty() || !Hira(right.front()) || i+len>5) continue;
            // The common okurigana are left outside by the minimum edit.
            // Try the literal form, then a matching dictionary form.
            for (size_t j=0;j<=3 && j<tail && i+j+len<6 && Hira(right[j]);++j) {
                const View x=text.substr(head-i,i+na+j),y=alt.substr(head-i,i+nb+j);
                if (View(L"いうくぐすつぬぶむる").find(right[j])!=View::npos)
                    consider(text.substr(head-i,i+na+j+1),alt.substr(head-i,i+nb+j+1),i,j+1,false);
                if (i || !IsWord(x) || !IsWord(y)) continue;
                for (auto ending:Endings(right[j],j+1<tail?right[j+1]:0)) {
                    wchar_t a[6],b[6];
                    std::copy(x.begin(),x.end(),a); std::copy(y.begin(),y.end(),b);
                    a[x.size()]=b[y.size()]=ending;
                    consider(View(a,x.size()+1),View(b,y.size()+1),i,j,true);
                }
            }
        }
        return best;
    }
    struct Cue { const Entry* entry; int distance; };
    using Clues=std::array<Cue,96>;
    void Words(View s,bool previous,Clues& clues,size_t& n) const {
        for (size_t i=0;i<s.size() && n<clues.size();) {
            if (!Content(s[i])) {++i;continue;}
            size_t len=1;
            while (len<6 && i+len<s.size() && Content(s[i+len])) ++len;
            const Entry* e=nullptr;
            for (;len;--len) {
                e=Find(s.substr(i,len));
                if (e) break;
            }
            if (!e || (len==1 && Kata(s[i]))) {++i;continue;}
            const size_t end=i+len;
            // Recover the lemma of common verbs in the context. If no
            // dictionary form is available, retain the original ideograph.
            if (len==1 && end<s.size() && Han(s[i]) && Hira(s[end])) {
                for (size_t j=0;j<3 && end+j<s.size() && Hira(s[end+j]);++j) {
                    if (const auto* v=Find(s.substr(i,j+2))) {
                        if (v->logRank<e->logRank || v->Name().back()==L'る') e=v;
                    }
                    for (const auto u:Endings(s[end+j],end+j+1<s.size()?s[end+j+1]:0)) {
                        wchar_t cand[5];
                        std::copy_n(s.begin()+i,j+1,cand);
                        cand[j+1]=u;
                        if (const auto* v=Find(View(cand,j+2));v && v->logRank+1600<e->logRank) e=v;
                    }
                }
            }
            const int distance=previous?-1-int(s.size()-end):1+int(i);
            clues[n++]={e,distance};
            i=end;
        }
    }

public:
    // Each index describes the relation between a pair and its shared
    // context, independent of the identity of the topic words.
    enum Index {
        Mode, Length, Left, Right, Verb, RankA, RankB, RankDiff, Pair,
        ClueCount, MaxA, MaxB, MaxDiff, MeanA, MeanB, MeanDiff,
        Advantage, Disadvantage, PeakDiff, PeakSide, Closest, Before, After,
        Weighted, WeightedDiff, SupportA, SupportB, Balance, StrongA, StrongB,
        ClosestPeak, UniqueA, UniqueB, NormalizedDiff, MaxWeighted, Count
    };
    using Features=std::array<float,Count>;
    AddySemantic138()=default;
    AddySemantic138(const AddySemantic138&)=delete;
    AddySemantic138& operator=(const AddySemantic138&)=delete;
    ~AddySemantic138(){Close();}
    void Close() {
        if (begin_) UnmapViewOfFile(begin_);
        if (mapping_) CloseHandle(mapping_);
        if (file_!=INVALID_HANDLE_VALUE) CloseHandle(file_);
        begin_=nullptr; mapping_=nullptr; file_=INVALID_HANDLE_VALUE;
        first_=nullptr; words_=nullptr; values_=nullptr; norms_=nullptr; dim_=0;
    }
    bool IsOpen() const {return dim_!=0;}
    uint32_t PayloadCrc() const {return IsOpen()?crc_:0;}
    bool Open(const std::wstring& path) {
        Close();
        file_=CreateFileW(path.c_str(),GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,nullptr);
        if (file_==INVALID_HANDLE_VALUE) return false;
        LARGE_INTEGER size={};
        if (!GetFileSizeEx(file_,&size) || size.QuadPart<(LONGLONG)sizeof(Header) || size.QuadPart>(160LL<<20)) {
            Close();return false;
        }
        mapping_=CreateFileMappingW(file_,nullptr,PAGE_READONLY,0,0,nullptr);
        if (mapping_) begin_=static_cast<const uint8_t*>(MapViewOfFile(mapping_,FILE_MAP_READ,0,0,0));
        if (!begin_ || !Bind((size_t)size.QuadPart)) {Close();return false;}
        return true;
    }
    Features Compare(View text,View alt,size_t head,size_t tail,bool extend=true) const {
        Features f={};
        const size_t n=std::min(text.size(),alt.size());
        if (!IsOpen() || text.size()>96 || alt.size()>96 || head>=n || tail>=n-head ||
            std::max(text.size(),alt.size())-head-tail>6) return f;
        const auto m=Select(text,alt,head,tail,extend);
        if (!m.a && !m.b) return f;
        const bool both=m.a && m.b;
        f[Mode]=both?2.f:(m.b?1.f:-1.f);
        f[Left]=float(m.left); f[Right]=float(m.right); f[Verb]=m.inflected;
        f[Length]=float(m.left+m.right)+float(m.inflected);
        if (m.a) f[RankA]=m.a->Rank();
        if (m.b) f[RankB]=m.b->Rank();
        f[RankDiff]=both?f[RankA]-f[RankB]:0.f;
        if (both) f[Pair]=Similar(m.a,m.b);
        Clues clues;
        size_t count=0;
        Words(text.substr(0,head-m.left),true,clues,count);
        Words(text.substr(text.size()-tail+m.right),false,clues,count);
        float total=0.f,closest=100.f,positive=0.f,negative=0.f;
        for (size_t k=0;k<count;++k) {
            const Entry* w=clues[k].entry;
            if (w==m.a || w==m.b) continue; // repetitions already have their own feature
            const float a=m.a?Similar(w,m.a):0.f,b=m.b?Similar(w,m.b):0.f;
            const float d=b-a;
            const float distance=float(std::abs(clues[k].distance));
            const float weight=std::clamp(.20f*w->Rank()-.10f,.28f,1.f)/(1.f+.04f*(distance-1.f));
            total+=weight;
            ++f[ClueCount];
            f[MaxA]=std::max(f[MaxA],a); f[MaxB]=std::max(f[MaxB],b);
            f[MeanA]+=weight*a; f[MeanB]+=weight*b;
            const float v=d*std::max(0.f,std::max(a,b));
            f[Advantage]=std::max(f[Advantage],v);
            f[Disadvantage]=std::max(f[Disadvantage],-v);
            if (std::abs(v)>std::abs(f[PeakDiff])) {
                f[PeakDiff]=v;
                f[PeakSide]=float(clues[k].distance);
            }
            if (distance<closest) {
                f[Closest]=d; f[ClosestPeak]=v; closest=distance;
            }
            f[clues[k].distance<0?Before:After]+=v*weight;
            f[Weighted]+=v*weight;
            f[WeightedDiff]+=d*weight;
            positive=std::max(positive,v*weight); negative=std::max(negative,-v*weight);
            f[SupportA]+=weight*std::max(0.f,a-.14f);
            f[SupportB]+=weight*std::max(0.f,b-.14f);
            if (a>.25f && a>b+.045f) ++f[StrongA];
            if (b>.25f && b>a+.045f) ++f[StrongB];
            if (a>.18f && b<.13f) ++f[UniqueA];
            if (b>.18f && a<.13f) ++f[UniqueB];
        }
        f[MaxDiff]=f[MaxB]-f[MaxA];
        f[Balance]=f[SupportB]-f[SupportA];
        f[MaxWeighted]=positive-negative;
        if (total>0.f) {
            f[MeanA]/=total; f[MeanB]/=total;
            f[MeanDiff]=f[MeanB]-f[MeanA];
            f[NormalizedDiff]=f[WeightedDiff]/std::sqrt(std::max(.10f,1.f-f[Pair])*total);
        }
        return f;
    }
};
