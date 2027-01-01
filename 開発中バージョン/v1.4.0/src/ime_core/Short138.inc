    // Only accept a complete inflection followed by a short sentence ending.
    static bool Ending138(wchar_t klass, View tail) {
        if (klass!=L'i') return Ending(klass,tail);
        static constexpr View endings[] = {
            L"い", L"いよ", L"いね", L"いな", L"いの", L"いよね", L"いかな", L"いです", L"いですか",
            L"かった", L"かったよ", L"かったね", L"かったです", L"くない", L"くないよ", L"くないです",
            L"くなった", L"くなってる", L"くなりました", L"いんだ", L"いんだけど", L"すぎる"
        };
        return std::find(std::begin(endings),std::end(endings),tail)!=std::end(endings);
    }

    // The reading stops before the conjugation. As in the manual rows,
    // reject multiple possible noun boundaries or inconsistent spellings.
    static bool Learned138(View whole,View s,std::wstring& best,size_t& boundary,size_t& stemEnd,int& freq,int minimum) {
        // The key and surface share a single string literal, separated by NUL.
        struct Entry { const wchar_t* key; wchar_t klass; uint8_t noun, count; };
        static constexpr Entry lexicon[] = {
#include "Short138Model.inc"
        };
        const View head=s.substr(0,3);
        auto it=std::lower_bound(std::begin(lexicon),std::end(lexicon),head,
            [](const Entry& e, View q) {return View(e.key)<q;});
        for (;it!=std::end(lexicon);++it) {
            const View key=it->key;
            if (key.substr(0,3)!=head) break;
            if (it->count<minimum || key.size()>=s.size() || s.substr(0,key.size())!=key ||
                !Ending138(it->klass,s.substr(key.size()))) continue;
            auto surface=std::wstring(it->key+key.size()+1)+std::wstring(whole.substr(key.size()));
            if (!best.empty() && (surface!=best || boundary!=it->noun || stemEnd!=key.size())) return false;
            best=std::move(surface);
            boundary=it->noun;
            stemEnd=key.size();
            freq=it->count;
        }
        return !best.empty();
    }
