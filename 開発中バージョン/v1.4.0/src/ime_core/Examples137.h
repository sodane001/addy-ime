#pragma once
#include "ModelChecksum.h"
#include <windows.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <cstdint>
#include <string>
#include <string_view>

// An inverted index of edited examples already distributed with Addy.
// The surrounding text can support an existing alternative. It is never
// copied to the candidate list and cannot introduce a new reading.
class AddyExamples137 {
    using View=std::wstring_view;
    struct Header {
        char magic[4];
        uint32_t version,words,samples,letters,reserved,bytes,crc;
    };
    struct Entry {
        wchar_t key[6];
        uint32_t first;
        uint16_t size,count;
        View Name() const { return {key,size}; }
    };
    struct Example { uint32_t offset; uint16_t left,right; };
    static_assert(sizeof(Header)==32 && sizeof(Entry)==20 && sizeof(Example)==8,"ADEX layout");
    HANDLE file_=INVALID_HANDLE_VALUE, mapping_=nullptr;
    const uint8_t* base_=nullptr;
    const uint8_t* weight_=nullptr;
    const Entry* words_=nullptr;
    const Example* examples_=nullptr;
    const wchar_t* pool_=nullptr;
    size_t size_=0;

    static uint32_t Crc(const uint8_t* p,size_t n) {
        return AddyModelFile::Crc32(p,n);
    }
    bool Bind(size_t length) {
        Header h;
        std::memcpy(&h,base_,sizeof(h));
        if (std::memcmp(h.magic,"ADEX",4) || h.version!=1 || h.reserved ||
            !h.words || h.words>150000 || h.samples<h.words || h.samples>2000000 ||
            uint64_t(h.bytes)+sizeof(h)!=length ||
            65536ull+20ull*h.words+8ull*h.samples+2ull*h.letters!=h.bytes) return false;
        weight_=base_+sizeof(Header);
        if (Crc(weight_,h.bytes)!=h.crc) return false;
        words_=reinterpret_cast<const Entry*>(weight_+65536);
        examples_=reinterpret_cast<const Example*>(words_+h.words);
        pool_=reinterpret_cast<const wchar_t*>(examples_+h.samples);
        size_t at=0;
        View prev;
        for (size_t i=0;i<h.words;++i) {
            const Entry& row=words_[i];
            if (!row.size || row.size>6 || !row.count || row.first!=at || row.Name()<=prev ||
                row.count>4096 || at+row.count>h.samples) return false;
            at+=row.count;
            prev=row.Name();
        }
        if (at!=h.samples) return false;
        at=0;
        for (size_t i=0;i<h.samples;++i) {
            const auto& s=examples_[i];
            if (s.offset!=at || s.left+s.right<1 || s.left+s.right>64) return false;
            at+=s.left+s.right;
        }
        if (at!=h.letters) return false;
        size_=h.words;
        return true;
    }
    const Entry* Find(View s) const {
        if (!size_ || s.empty() || s.size()>6) return nullptr;
        const auto* end=words_+size_;
        const auto* p=std::lower_bound(words_,end,s,[](const Entry& a, View b){return a.Name()<b;});
        return p!=end && p->Name()==s ? p : nullptr;
    }
    struct Query {
        View left,right;
        // Fast filter only. A full code-unit match is still required.
        uint8_t seen[512]={};
        Query(View a,View b):left(a),right(b) {
            for (auto s:{a,b}) for (auto c:s) seen[c&511]=1;
        }
    };
    struct Evidence {
        float support=0, left=0, right=0, nearScore=0, overlap=0, gram=0, peak=0,
              next=0, weight=0, strong=0, both=0;
        void See(float a,float b,float common,float sequence) {
            left=std::max(left,a);
            right=std::max(right,b);
            nearScore=std::max(nearScore,a+b);
            overlap=std::max(overlap,common);
            gram=std::max(gram,sequence);
            const float total=common+sequence+.75f*(a+b);
            if (total>peak) {next=peak;peak=total;}
            else next=std::max(next,total);
            weight+=std::max(0.f,total-1.f);
            strong+=total>=3.5f;
            both=std::max(both,std::min(a,b));
        }
        using Array=std::array<float,11>;
        Array Values() const {return {support,left,right,nearScore,overlap,gram,peak,next,weight,strong,both};}
    };

    // Adjacent complements and inflections matter even when two sentences
    // have different subjects. Less common shared characters carry more weight.
    float Adjacent(View query,View sample,bool left) const {
        const size_t n=std::min(query.size(),sample.size());
        size_t i=0;
        float v=0.f;
        while (i<n && i<10) {
            wchar_t c=query[left?query.size()-1-i:i];
            if (sample[left?sample.size()-1-i:i]!=c) break;
            v+=.38f+weight_[c]*(1.f/115.f);
            ++i;
        }
        if (i==n && sample.size()==query.size()) v+=.42f;
        return v;
    }
    Evidence Rate(const Entry* entry,const Query& q) const {
        Evidence out;
        if (!entry) return out;
        out.support=(float)entry->count;
        for (size_t i=0;i<entry->count;++i) {
            const Example& e=examples_[entry->first+i];
            View l(pool_+e.offset,e.left),r(pool_+e.offset+e.left,e.right);
            float common=0,sequence=0;
            for (int side=0;side<2;++side) {
                View s=side?r:l, nearSide=side?q.right:q.left, farSide=side?q.left:q.right;
                for (size_t at=0;at<s.size();++at) {
                    const wchar_t c=s[at];
                    if (!q.seen[c&511] || !weight_[c]) continue;
                    const float idf=weight_[c]*(1.f/110.f);
                    const auto check=[&](View y,float factor) {
                        const auto p=y.find(c);
                        if (p==View::npos) return false;
                        common+=factor*idf;
                        float extra=0.f;
                        if (p && at && s[at-1]==y[p-1]) extra+=weight_[s[at-1]]?.82f:.24f;
                        if (p+1<y.size() && at+1<s.size() && s[at+1]==y[p+1])
                            extra+=weight_[s[at+1]]?.82f:.24f;
                        sequence+=factor*extra;
                        return true;
                    };
                    if (!check(nearSide,1.f)) check(farSide,.72f);
                }
            }
            out.See(Adjacent(q.left,l,true),Adjacent(q.right,r,false),common,sequence);
        }
        out.weight/=1.f+out.support;
        out.strong/=2.f+out.support;
        return out;
    }
    static bool Han(wchar_t c) {return c>=0x4e00 && c<=0x9fff;}
public:
    AddyExamples137()=default;
    AddyExamples137(const AddyExamples137&)=delete;
    AddyExamples137& operator=(const AddyExamples137&)=delete;
    ~AddyExamples137(){Close();}
    void Close() {
        if (base_) UnmapViewOfFile(base_);
        if (mapping_) CloseHandle(mapping_);
        if (file_!=INVALID_HANDLE_VALUE) CloseHandle(file_);
        base_=weight_=nullptr;
        words_=nullptr; examples_=nullptr; pool_=nullptr;
        file_=INVALID_HANDLE_VALUE; mapping_=nullptr; size_=0;
    }
    bool Open(const std::wstring& path) {
        Close();
        file_=CreateFileW(path.c_str(),GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,nullptr);
        if (file_==INVALID_HANDLE_VALUE) return false;
        LARGE_INTEGER size={};
        if (!GetFileSizeEx(file_,&size) || size.QuadPart<32 || size.QuadPart>(96LL<<20)) {Close();return false;}
        mapping_=CreateFileMappingW(file_,nullptr,PAGE_READONLY,0,0,nullptr);
        if (mapping_) base_=static_cast<const uint8_t*>(MapViewOfFile(mapping_,FILE_MAP_READ,0,0,0));
        if (!base_ || !Bind((size_t)size.QuadPart)) {Close();return false;}
        return true;
    }
    bool IsOpen() const {return size_!=0;}

    using Features=std::array<float,35>;
    Features Compare(View a,View b,size_t head,size_t tail) const {
        Features f={};
        const size_t limit=std::min(a.size(),b.size());
        if (!IsOpen() || head>=limit || tail>=limit-head || head+tail<2 ||
            a.size()>96 || b.size()>96 || (!Han(a[head]) && !Han(b[head]))) return f;
        size_t l=0,r=0,best=0,h=head,t=tail;
        while (l<head && l<3 && Han(a[head-l-1])) ++l;
        while (r<tail && r<3 && Han(a[a.size()-tail+r])) ++r;
        const Entry *x=nullptr,*y=nullptr;
        for (size_t i=0;i<=l;++i) for(size_t j=0;j<=r;++j) {
            if (head+tail<i+j+2) continue;
            const auto* u=Find(a.substr(head-i,a.size()-head-tail+i+j));
            const auto* v=Find(b.substr(head-i,b.size()-head-tail+i+j));
            if (!u && !v) continue;
            const size_t value=(u&&v?12:1)+i+j;
            if (value>best) {best=value;h=head-i;t=tail-j;x=u;y=v;}
        }
        if (!best) return f;
        const Query q(a.substr(0,h),a.substr(a.size()-t));
        const auto first=Rate(x,q).Values(),second=Rate(y,q).Values();
        for (size_t k=0;k<first.size();++k) {
            f[k*3]=first[k]; f[k*3+1]=second[k]; f[k*3+2]=second[k]-first[k];
        }
        f[33]=float(head+tail-h-t);
        f[34]=float(std::log((second[0]+1.f)/(first[0]+1.f)));
        return f;
    }
};
