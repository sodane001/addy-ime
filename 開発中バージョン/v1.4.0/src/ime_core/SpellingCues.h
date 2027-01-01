#pragma once
#include "ModelChecksum.h"
#include <windows.h>
#include <cstdint>
#include <cstring>
#include <string>
#include <string_view>
#include <algorithm>

// Positive associations of a spelling with *other* words in the sentence.
// Inputs are the same local corpus as ADCT. No external models or user data.
// A cue can compare two existing alternatives but cannot supply a new spelling.
class AddySpellingCues {
    using View = std::wstring_view;
    struct Header {
        char magic[4];
        uint32_t version, count, keys, bytes, crc;
    };
    struct Row {
        wchar_t form[6];
        uint32_t start;
        uint16_t size, tagged;
        uint32_t plain;
        View Name() const {
            size_t n=6;
            while (n && !form[n-1]) --n;
            return {form,n};
        }
    };
    static_assert(sizeof(Header)==24 && sizeof(Row)==24 && sizeof(wchar_t)==2);
    HANDLE file_ = INVALID_HANDLE_VALUE, mapping_ = nullptr;
    const uint8_t* data_ = nullptr;
    const Row* entries_ = nullptr;
    const uint32_t* keys_ = nullptr;
    const uint16_t* scores_ = nullptr;
    size_t count_ = 0;
    static bool Han(wchar_t c) {return c>=L'一' && c<=L'鿿';}
    static bool Kana(wchar_t c) {return c>=L'ァ' && c<=L'ヺ';}
    static uint32_t Checksum(const uint8_t* p, size_t n) {
        return AddyModelFile::Crc32(p,n);
    }
    bool Bind(size_t size) {
        Header h{};
        std::memcpy(&h,data_,sizeof h);
        if (std::memcmp(h.magic,"ADSC",4) || h.version!=1 || !h.count || h.count>100000 ||
            uint64_t(h.count)*sizeof(Row)+uint64_t(h.keys)*6!=h.bytes ||
            sizeof(h)+uint64_t(h.bytes)!=size || Checksum(data_+sizeof h,h.bytes)!=h.crc) return false;
        entries_=reinterpret_cast<const Row*>(data_+sizeof h);
        keys_=reinterpret_cast<const uint32_t*>(entries_+h.count);
        scores_=reinterpret_cast<const uint16_t*>(keys_+h.keys);
        size_t cursor=0;
        View last;
        for (size_t i=0;i<h.count;++i) {
            const auto& r=entries_[i];
            auto word=r.Name();
            if (word.empty() || !Han(word.front()) || word<=last || word.find(L'\0')!=View::npos ||
                !r.tagged || !r.size || r.size>256 || r.start!=cursor || cursor+r.size>h.keys) return false;
            uint32_t prev=0;
            for (size_t j=0;j<r.size;++j,++cursor) {
                const auto key=keys_[cursor];
                if (key<=prev || !scores_[cursor] || scores_[cursor]>2560) return false;
                prev=key;
            }
            last=word;
        }
        if (cursor!=h.keys) return false;
        count_=h.count;
        return true;
    }
    const Row* Find(View name) const {
        if (!count_ || name.empty() || name.size()>6) return nullptr;
        auto end=entries_+count_;
        auto it=std::lower_bound(entries_,end,name,[](const Row& r,View x){return r.Name()<x;});
        return it!=end && it->Name()==name ? it : nullptr;
    }
    int Value(const Row& row,uint32_t key) const {
        const auto end=keys_+row.start+row.size;
        const auto it=std::lower_bound(keys_+row.start,end,key);
        return it!=end && *it==key ? scores_[it-keys_] : 0;
    }
    struct Best {
        int first=0,second=0;
        void See(int n) {
            if (n>first) {second=first;first=n;}
            else if (n<first && n>second) second=n;
        }
        double Score() const {return (first+.40*second)/256.;}
    };
public:
    AddySpellingCues()=default;
    AddySpellingCues(const AddySpellingCues&)=delete;
    AddySpellingCues& operator=(const AddySpellingCues&)=delete;
    ~AddySpellingCues(){Close();}
    void Close() {
        if (data_) UnmapViewOfFile(data_);
        if (mapping_) CloseHandle(mapping_);
        if (file_!=INVALID_HANDLE_VALUE) CloseHandle(file_);
        file_=INVALID_HANDLE_VALUE; mapping_=nullptr; data_=nullptr;
        count_=0; entries_=nullptr; keys_=nullptr; scores_=nullptr;
    }
    bool Open(const std::wstring& path) {
        Close();
        file_=CreateFileW(path.c_str(),GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_DELETE,
                           nullptr,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,nullptr);
        if (file_==INVALID_HANDLE_VALUE) return false;
        LARGE_INTEGER size{};
        if (GetFileSizeEx(file_,&size) && size.QuadPart>=LONGLONG(sizeof(Header)) && size.QuadPart<=(64LL<<20)) {
            mapping_=CreateFileMappingW(file_,nullptr,PAGE_READONLY,0,0,nullptr);
            if (mapping_) data_=static_cast<const uint8_t*>(MapViewOfFile(mapping_,FILE_MAP_READ,0,0,0));
            if (data_ && Bind(size_t(size.QuadPart))) return true;
        }
        Close();
        return false;
    }
    bool IsOpen() const {return count_!=0;}
    struct Match {
        View first, second, left, right;
        uint32_t frequency=0, alternative=0;
        double singles=0, pairs=0;
        bool adjacent=false;
        double Margin() const {return singles+.75*pairs;}
        bool Compound() const {return first.size()>=2 && second.size()>=2;}
        int Content() const {
            int n=0;
            for (auto side : {left,right})
                for (wchar_t c:side)
                    if (Han(c) || Kana(c)) ++n;
            return n;
        }
    };
    bool Compare(View a, View b, Match& result) const {
        result={};
        if (!count_ || a.size()>96 || b.size()>96) return false;
        size_t h=0,t=0;
        const auto limit=std::min(a.size(),b.size());
        while (h<limit && a[h]==b[h]) ++h;
        while (h+t<limit && a[a.size()-1-t]==b[b.size()-1-t]) ++t;
        if (h+t<2 || h+t==limit || !Han(a[h]) || !Han(b[h]) ||
            a.size()-h-t>6 || b.size()-h-t>6) return false;
        // The shared second character in 家事/火事 is part of the target.
        // Prefer the longest attested pair and never use that character as evidence.
        size_t l=0,r=0;
        while (l<h && l<3 && Han(a[h-1-l])) ++l;
        while (r<t && r<3 && Han(a[a.size()-t+r])) ++r;
        const Row *x=nullptr,*y=nullptr;
        size_t best=0;
        for (size_t i=0;i<=l;++i) for (size_t j=0;j<=r;++j) {
            if (x && i+j<=best) continue;
            auto first=Find(a.substr(h-i,a.size()-h-t+i+j));
            if (!first) continue;
            auto second=Find(b.substr(h-i,b.size()-h-t+i+j));
            if (!second) continue;
            x=first; y=second; best=i+j;
            result.left=a.substr(0,h-i); result.right=a.substr(a.size()-t+j);
        }
        if (!x || result.left.size()+result.right.size()<2) return false;
        result.first=x->Name(); result.second=y->Name();
        result.adjacent=l+r>best;
        result.frequency=x->plain; result.alternative=y->plain;
        Best plus,minus;
        int biPlus=0,biMinus=0;
        for (View context:{result.left,result.right}) {
            wchar_t prev=0;
            for (const auto c:context) {
                if (Han(c)) {
                    const int d=Value(*y,c)-Value(*x,c);
                    plus.See(d); minus.See(-d);
                }
                if ((Han(prev)&&Han(c)) || (Kana(prev)&&Kana(c))) {
                    const uint32_t k=(uint32_t(prev)<<16)|c;
                    const int d=Value(*y,k)-Value(*x,k);
                    biPlus=std::max(biPlus,d); biMinus=std::max(biMinus,-d);
                }
                prev=c;
            }
        }
        result.singles=plus.Score()-minus.Score();
        result.pairs=(biPlus-biMinus)/256.;
        return true;
    }
};
