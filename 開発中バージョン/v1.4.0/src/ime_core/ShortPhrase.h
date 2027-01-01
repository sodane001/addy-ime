#pragma once
#include "ModelChecksum.h"
#include <windows.h>
#include <algorithm>
#include <cstdint>
#include <cstring>
#include <initializer_list>
#include <string>
#include <string_view>
#include <vector>
#include <unordered_map>
#include "Collocation.h"

// Read-only, sorted UTF-16 phrases. No queries reach the file system after
// Open; clients use the copy in the conversion server. See usage_v135/pack.py.
class AddyShortPhrase {
    using View = std::wstring_view;
    struct Header {
        char magic[4];
        uint32_t version, entries, units, bytes, crc;
    };
    struct Row {
        uint32_t offset;
        uint8_t reading, text, count, kind;
    };
    static_assert(sizeof(Header) == 24 && sizeof(Row) == 8 && sizeof(wchar_t) == 2);
    const Row* rows_ = nullptr;
    const wchar_t* pool_ = nullptr;
    size_t count_ = 0;
    HANDLE file_ = INVALID_HANDLE_VALUE, mapping_ = nullptr;
    const uint8_t* base_ = nullptr;

    static uint32_t Checksum(const uint8_t* bytes, size_t n) {
        return AddyModelFile::Crc32(bytes,n);
    }
    View Key(const Row& row) const { return {pool_ + row.offset, row.reading}; }
    bool Bind(size_t n) {
        Header h;
        std::memcpy(&h, base_, sizeof h);
        if (std::memcmp(h.magic, "ADSP", 4) || h.version != 1 || !h.entries || h.entries > 1000000 ||
            h.bytes != uint64_t(h.entries) * sizeof(Row) + uint64_t(h.units) * 2 ||
            h.bytes + sizeof h != n || Checksum(base_ + sizeof h, h.bytes) != h.crc) return false;
        rows_ = reinterpret_cast<const Row*>(base_ + sizeof h);
        pool_ = reinterpret_cast<const wchar_t*>(rows_ + h.entries);
        size_t offset = 0;
        View last;
        for (size_t i = 0; i < h.entries; ++i) {
            const auto& e = rows_[i];
            if (e.offset != offset || e.reading < 2 || e.reading > 32 || !e.text || e.text > 40 ||
                e.kind < 1 || e.kind > 4 || (e.kind == 2 || e.kind == 3 ? e.count < 2 : e.count != 0))
                return false;
            offset += e.reading + e.text;
            if (offset > h.units || Key(e) <= last) return false;
            last = Key(e);
        }
        if (offset != h.units) return false;
        count_ = h.entries;
        return true;
    }
    const Row* Lookup(View s) const {
        if (!count_ || s.size() < 2 || s.size() > 32) return nullptr;
        const Row* end = rows_ + count_;
        const Row* it = std::lower_bound(rows_, end, s, [this](const Row& a, View b) { return Key(a) < b; });
        return it < end && Key(*it) == s ? it : nullptr;
    }

    // Only plain inflections, sentence particles and punctuation may follow
    // observed pairs. Never append the unconverted tail of an arbitrary noun.
    static bool Ending(View t) {
        if (t.empty()) return true;
        static constexpr View suffixes[] = {
            L"た", L"て", L"で", L"だ", L"る", L"よ", L"ね", L"の", L"な", L"し", L"か", L"も", L"と",
            L"ない", L"ます", L"たい", L"てる", L"でる", L"てた", L"なきゃ", L"たよ", L"たね", L"たら",
            L"よう", L"ようか", L"ようよ", L"ようね", L"そう", L"です", L"ですか", L"たの", L"たか",
            L"るよ", L"るね", L"たんだ", L"てね", L"てよ", L"だよ", L"だね", L"かな", L"かも",
            L"だった", L"でした", L"ました", L"ましたか", L"ません", L"ませんか", L"ましょう",
            L"ている", L"ていた", L"てます", L"てない", L"ながら", L"なかった", L"てください"
        };
        for (View s : suffixes) if (t == s) return true;
        return false;
    }

    // The corpus may stop at the sound change before て / た. Check the
    // spelling AND reading of a stem: 急い (いそい) and 書い both end in
    // い, but only the former takes a voiced ending. Keep nominal uses of
    // the continuative form (帰りです) and exact dictionary entries intact.
    static bool Inflects(View reading, View text, View tail) {
        if (tail.empty() || text.empty() || reading.empty()) return true;
        const auto last = text.back();
        if (last != reading.back() || last < L'ぁ' || last > L'ゖ') return true;
        const bool te = tail[0] == L'て' || (tail[0] == L'た' && tail != L"たい");
        const bool de = tail == L"だ" || tail == L"で" || tail == L"だよ" ||
                        tail == L"だね" || tail == L"でる";
        // An observed compound in 増し can collide with a polite verb:
        // 買い + ました, 取り + ました. Keep explicit 買い増します and
        // standalone 増した, but let the normal decoder rank this ambiguity.
        if (te && text.size()>=4 && text.substr(text.size()-2)==L"増し" && text.find(L'を')!=View::npos &&
            reading.size()>=2 && reading.substr(reading.size()-2)==L"まし" &&
            View(L"いきぎしちびみりけげせてねべめれ").find(text[text.size()-3])!=View::npos &&
            (tail==L"た" || tail==L"て" || tail==L"たか" || tail==L"たよ" || tail==L"たね" ||
             tail==L"たら" || tail==L"たの" || tail==L"たんだ" || tail==L"てね")) return false;
        if (last == L'っ') return te;
        if (last == L'ん' && te) return false;
        if (View(L"いきぎしちにびみりん").find(last) == View::npos) return true;

        // A small index into the existing lemma table, shared across all
        // open dictionaries. Views and row pointers refer to static data.
        static const auto verbs = [] {
            std::unordered_map<View, std::vector<const AddyCollocLemma*>> index;
            for (const auto& e : kAddyCollocLemmas) {
                if (!CollocationTable::GodanRow(e.klass) && e.klass != L'1') continue;
                if (CollocationTable::KanaStem(e)) continue;
                auto& bucket = index[e.ss];
                if (std::none_of(bucket.begin(), bucket.end(), [&](const auto* p) {
                        return p->klass == e.klass && View(p->sr) == e.sr;
                    })) bucket.push_back(&e);
            }
            return index;
        }();
        size_t i = text.size() - 1;
        while (i && text[i-1] >= L'ぁ' && text[i-1] <= L'ゖ') --i;
        const size_t before = i;
        while (i && text[i-1] >= L'一' && text[i-1] <= L'鿿') --i;
        if (i == before) return true;
        const auto full = text.substr(i);
        auto ends = [](View value, View ending) {
            return value.size() >= ending.size() && value.substr(value.size() - ending.size()) == ending;
        };
        auto at = verbs.find(full.substr(0, full.size()-1));
        if (at == verbs.end()) return true;
        bool known = false;
        for (auto* e : at->second) {
            const auto* row = CollocationTable::GodanRow(e->klass);
            if (!row || !ends(reading.substr(0, reading.size()-1), e->sr)) continue;
            if (last == row[5] && last != row[1]) {
                known = true;
                const bool voiced = last == L'ん' || e->klass == L'g';
                if (voiced ? de : te) return true;
            } else if (last == row[1]) {
                known = true;
                if (!te || last == L'し') return true;
            }
        }
        if (!known) return true;
        // A different class may have the same okurigana, e.g. 降り (おり).
        auto one = verbs.find(full);
        if (one != verbs.end()) {
            for (auto* e : one->second)
                if (e->klass == L'1' && ends(reading, e->sr)) return true;
        }
        return false;
    }

    // The verb table records deliberate kana spellings (鼻をかむ, 嘘をつく).
    // Do not let an automatically extracted pair overrule one of those rows.
    // Keep the ordinary verb analysis for passive and potential forms.
    static bool KanaPreference138(View reading, View surface) {
        const auto i=reading.find(L'を'), j=surface.find(L'を');
        if (i==View::npos || j==View::npos || !i || !j || i>9 || reading.size()<i+3 ||
            reading.find(L'を',i+1)!=View::npos) return false;
        const auto verb=reading.substr(i+1);
        if (verb.find(L'れ')!=View::npos || verb==surface.substr(j+1)) return false;
        const std::wstring key(reading.substr(0,i));
        std::wstring out;
        size_t rest=0;
        if (!CollocationTable::Get().DecideSecondLemma(std::wstring(surface.substr(0,j+1)),
                std::wstring(verb),out,&rest,&key,1) || out!=verb || !rest || rest>=verb.size()) return false;
        // Confirm identical okurigana after the proposed kana stem.
        // 頭を隠した is not 頭をかく followed by a particle.
        const auto written=surface.substr(j+1);
        return written.size()>rest && written.substr(written.size()-rest)==verb.substr(verb.size()-rest);
    }

    // Match Kana literally, including the reading of Katakana. A run of
    // Kanji can consume multiple Kana, but cannot cross a literal anchor.
    static bool Fits(View r, View s) {
        if (r.empty() || s.empty() || s.size() > r.size() || r.size() > 40) return false;
        uint64_t bits = 1;
        const uint64_t mask = (uint64_t(2) << r.size()) - 1;
        for (auto c : s) {
            if (c >= L'ァ' && c <= L'ヶ') c -= 0x60;
            if ((c >= L'一' && c <= L'鿿') || c == L'々') {
                const auto keep = bits;
                bits = 0;
                for (unsigned j = 1; j <= 6; ++j) bits |= keep << j;
            } else {
                uint64_t literal = 0;
                for (size_t j = 0; j < r.size(); ++j) if (r[j] == c) literal |= uint64_t(1) << j;
                bits = (bits & literal) << 1;
            }
            bits &= mask;
            if (!bits) return false;
        }
        return (bits >> r.size()) != 0;
    }

public:
    AddyShortPhrase() = default;
    AddyShortPhrase(const AddyShortPhrase&) = delete;
    AddyShortPhrase& operator=(const AddyShortPhrase&) = delete;
    ~AddyShortPhrase() { Close(); }
    void Close() {
        if (base_) UnmapViewOfFile(base_);
        if (mapping_) CloseHandle(mapping_);
        if (file_ != INVALID_HANDLE_VALUE) CloseHandle(file_);
        rows_ = nullptr;
        pool_ = nullptr;
        count_ = 0;
        base_ = nullptr;
        mapping_ = nullptr;
        file_ = INVALID_HANDLE_VALUE;
    }
    bool IsOpen() const { return count_ != 0; }
    bool Open(const std::wstring& path) {
        Close();
        file_ = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_DELETE, nullptr,
                            OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (file_ == INVALID_HANDLE_VALUE) return false;
        LARGE_INTEGER size{};
        if (GetFileSizeEx(file_, &size) && size.QuadPart >= (LONGLONG)sizeof(Header) && size.QuadPart <= (64LL << 20)) {
            mapping_ = CreateFileMappingW(file_, nullptr, PAGE_READONLY, 0, 0, nullptr);
            if (mapping_) base_ = static_cast<const uint8_t*>(MapViewOfFile(mapping_, FILE_MAP_READ, 0, 0, 0));
            if (base_ && Bind(size_t(size.QuadPart))) return true;
        }
        Close();
        return false;
    }

    struct Match {
        std::wstring text;
        size_t consumed = 0;
        int kind = 0, count = 0;
        bool Curated() const { return kind == 1 || kind == 4; }
    };

    Match Find(View whole, int flags, int threshold, int omitted) const {
        if (!count_ || !flags || whole.size() > 36) return {};
        View s = whole;
        while (!s.empty() && View(L"。！？、!?…").find(s.back()) != View::npos) s.remove_suffix(1);
        if (s.size() < 2 || s.size() > 32) return {};
        for (size_t tail = 0; tail <= 6 && tail + 2 <= s.size(); ++tail) {
            const auto n = s.size() - tail;
            if (tail && (!(flags & 16) || n < 4 || n > 15 || !Ending(s.substr(n)))) continue;
            const auto* row = Lookup(s.substr(0, n));
            if (!row || !(flags & (1 << (row->kind - 1)))) continue;
            if (row->kind == 2 && row->count < threshold) continue;
            if (row->kind == 3 && row->count < omitted) continue;
            if (tail && row->kind != 2) continue;
            if (tail && !Inflects(Key(*row), {pool_ + row->offset + row->reading, row->text}, s.substr(n))) continue;
            if (row->kind == 2 && s.size() >= 4 && (s.substr(s.size()-4) == L"について" ||
                                   s.substr(s.size()-4) == L"によって")) continue;
            Match m{std::wstring(pool_ + row->offset + row->reading, row->text), n, row->kind, row->count};
            // The continuative 言い is observed inside 〜と言います. A
            // verb followed by sentence-final といい can instead be advice.
            if (row->kind==2 && n>3 && s.substr(n-3,3)==L"といい" && m.text.size()>3 &&
                m.text.substr(m.text.size()-3)==L"と言い" &&
                View(L"うくぐすつぬぶむる").find(s[n-4])!=View::npos) {
                const auto last=s.substr(n);
                if ((whole.size()==s.size() || whole[s.size()]!=L'、') &&
                    (last.empty() || last==L"よ" || last==L"ね" || last==L"な" || last==L"かな" ||
                     last==L"かも" || last==L"です" || last==L"ですか")) m.text[m.text.size()-2]=L'い';
            }
            m.text += whole.substr(n);
            if (row->kind==2 && KanaPreference138(s,View(m.text).substr(0,m.text.size()-(whole.size()-s.size())))) continue;
            return m;
        }
        return {};
    }

private:
    // Resolve a spoken ending using only the spelling of a complete
    // hand-curated phrase. The preceding kana are not looked up separately:
    // this cannot turn e.g. a name or a noun + で into a new verb. The
    // caller of FollowUp136 also protects registered words and preferences.
    Match Spoken137(View whole, View text) const {
        if (text.size() > 32) return {};
        const auto ends=[](View s, View tail) {
            return s.size() >= tail.size() && s.substr(s.size()-tail.size()) == tail;
        };
        // First fix the verb boundary. Check both reading and spelling of
        // each anchor. いる and 要る cannot be substituted for one another.
        auto anchored=[&](size_t n, std::initializer_list<View> anchors) -> Match {
            if (n < 2 || n >= text.size()) return {};
            std::wstring key(text.substr(0,n));
            View agreed;
            for (const auto tail : anchors) {
                key.resize(n);
                key += tail;
                const auto* row=Lookup(key);
                if (!row || row->kind!=1) continue;
                const View phrase(pool_+row->offset+row->reading,row->text);
                if (phrase.size()<=tail.size() || !ends(phrase,tail)) continue;
                const auto stem=phrase.substr(0,phrase.size()-tail.size());
                if (!agreed.empty() && agreed!=stem) return {};
                agreed=stem;
            }
            if (agreed.empty()) return {};
            Match out{std::wstring(agreed),text.size(),1,0};
            out.text+=whole.substr(n);
            return out;
        };

        // Productive て / で alternation. The contracted spelling preserves
        // the user's exact kana, including small っ and the voiced sound.
        // No use of arbitrary bare て, で, た or だ as lexical evidence.
        static constexpr View te[] = {
            L"てんの",L"てんのか",L"てんのかな",L"てんだ",L"てんだよ",L"てんだね",
            L"てんだけど",L"てんだっけ",L"てんだよね",L"てんのに",
            L"てくんない",L"てくんないかな",L"てくれない",L"てくれないかな",
            L"てもらえない",L"てもらえないかな",L"てもらっていい",
            L"といてくれる",L"といてほしい",L"といてください",L"といてもらえる",
            L"といてくんない",L"といたっけ",L"とこっか",L"とこっかな",L"とこうか",L"とこうかな",
            L"ちゃった",L"ちゃったよ",L"ちゃったね",L"ちゃったの",L"ちゃったかも"
        };
        for (View tail : te) {
            if (text.size()<tail.size()+2) continue;
            const auto n=text.size()-tail.size();
            if (text.substr(n+1)!=tail.substr(1)) continue;
            // Initial consonant: て/で, と/ど, ち/じ (ちゃう/じゃう).
            const auto c=text[n], t=tail.front();
            const bool question=tail.substr(0,2)==L"てん";
            const bool completion=t==L'ち';
            if (c==t) {
                // A plain てる can be part of 捨てる or 建てる. Its
                // nasalised question is valid, but 捨ちゃった is not.
                if (question || text[n-1]==L'っ')
                    return anchored(n,{L"てる",L"ている",L"ておく",L"といて",L"てくれる",L"てください",L"てしまった"});
                if (completion)
                    return anchored(n,{L"ている",L"ておく",L"といて",L"てくれる",L"てください",L"てしまった"});
                return anchored(n,{L"ておく",L"といて",L"てくれる",L"てください",L"てもらえる"});
            }
            if ((t==L'て' && c==L'で') || (t==L'と' && c==L'ど') || (t==L'ち' && c==L'じ')) {
                if (text[n-1]!=L'ん' && text[n-1]!=L'い') continue;
                if (question || completion)
                    return anchored(n,{L"でる",L"でいる",L"でおく",L"どいて",L"でくれる",L"でください",L"でしまった"});
                return anchored(n,{L"でおく",L"どいて",L"でくれる",L"でください",L"でもらえる"});
            }
        }

        // A nasalised ら in colloquial negatives. Try the longer pattern
        // first, before a suffix such as んない can consume its ending.
        for (View ending : {L"んない",L"んないね",L"んないよ",L"んないの",L"んないかな",L"んなかった"}) {
            if (!ends(text,ending)) continue;
            const auto n=text.size()-ending.size();
            if (n && text[n-1]==L'ら') return anchored(n-1,{L"られない",L"られなかった"});
            return anchored(n,{L"らない",L"らなかった"});
        }
        // 読もうか -> 読もっか. A う at the end of an arbitrary word
        // is insufficient. Require an actual volitional question.
        for (View ending : {L"っか",L"っかな"}) {
            if (!ends(text,ending)) continue;
            const size_t n=text.size()-ending.size();
            if (!n || View(L"おこごそとぼもよろ").find(text[n-1])==View::npos) continue;
            auto out=anchored(n,{L"うか",L"うかな",L"うよ",L"うね"});
            if (out.text.size()<=whole.size()-n) return {};
            const auto stem=View(out.text).substr(0,out.text.size()-(whole.size()-n));
            // 行けそう, ありがとう, and だろう do not establish
            // volition. Keep stems such as 話そ and 待と.
            if (ends(stem,L"だろ")) return {};
            if (stem.back()==L'そ' || stem.back()==L'と') {
                if (stem.size()<2 || stem[stem.size()-2]<L'一' || stem[stem.size()-2]>L'鿿') return {};
            }
            return out;
        }
        return {};
    }

public:
    // In short messages the final particle comes after a complete predicate.
    // Do not extend a bare noun or incomplete stem, and keep the punctuation.
    // "て / た" inflections of observed pairs use the separate verb test above.
    Match FollowUp136(View whole, int flags) const {
        if (!count_ || !(flags&1) || whole.size()<5 || whole.size()>36) return {};
        View text=whole;
        while (!text.empty() && View(L"。！？、!?…").find(text.back())!=View::npos) text.remove_suffix(1);
        if (text.size()<5) return {};
        const auto ends=[](View s, View t){return s.size()>=t.size() && s.substr(s.size()-t.size())==t;};
        for (View ending : {L"んですけど",L"んだけど",L"んだよね",L"んですか",L"んだよ",L"んだね",
                            L"のかな",L"かな",L"かも",L"よね",L"ね",L"よ",L"の"}) {
            if (text.size()<ending.size()+4 || !ends(text,ending)) continue;
            const size_t n=text.size()-ending.size();
            const auto* row=Lookup(text.substr(0,n));
            if (!row || row->kind!=1) continue;
            const View phrase(pool_+row->offset+row->reading,row->text);
            const bool plain=ends(phrase,L"ない") || ends(phrase,L"たい") || ends(phrase,L"なった") ||
                ends(phrase,L"てる") || ends(phrase,L"でる") || ends(phrase,L"いる") ||
                ends(phrase,L"ある") || ends(phrase,L"った") || ends(phrase,L"いた") ||
                ends(phrase,L"した") || ends(phrase,L"んだ") || ends(phrase,L"いてた") ||
                ends(phrase,L"てた") || ends(phrase,L"くれる") || ends(phrase,L"できる") ||
                ends(phrase,L"来た") || ends(phrase,L"見た") || ends(phrase,L"出た") ||
                ends(phrase,L"着く") || ends(phrase,L"行く") || ends(phrase,L"帰る") ||
                ends(phrase,L"出る") || ends(phrase,L"する") || ends(phrase,L"できた") ||
                (ends(phrase,L"かも") && (ending==L"ね" || ending==L"よ"));
            const bool polite=ends(phrase,L"ます") || ends(phrase,L"です") ||
                ends(phrase,L"ました") || ends(phrase,L"ません");
            if (polite ? !(ending==L"ね" || ending==L"よ" || ending==L"よね") : !plain) continue;
            // Do not turn another ending such as んだ + んだけど into a new phrase.
            if (ends(phrase,L"んだ") && ending.front()==L'ん') continue;
            Match out{std::wstring(phrase),n,1,0};
            out.text+=whole.substr(n);
            return out;
        }
        return Spoken137(whole,text);
    }

    // Split only at an unambiguous reading boundary, or at an exact match
    // with an existing clause. Refuse doubtful partial conversions.
    static bool Split(const std::vector<std::wstring>& parts, View text,
                      const std::vector<std::pair<std::wstring, std::wstring>>& hints,
                      std::vector<std::wstring>& out) {
        if (parts.empty() || text.size() < parts.size()) return false;
        size_t start = 0;
        for (size_t i = 0; i + 1 < parts.size(); ++i) {
            const auto& r = parts[i];
            std::wstring rest;
            for (size_t k = i+1; k < parts.size(); ++k) rest += parts[k];
            size_t cut = 0;
            for (size_t end = start+1; end < text.size() && end <= start+r.size(); ++end) {
                auto piece = text.substr(start, end-start);
                if (!Fits(r, piece) || !Fits(rest, text.substr(end))) continue;
                if (hints.size() == parts.size() && hints[i].first == r && piece == hints[i].second) {
                    cut = end;
                    break;
                }
                cut = cut ? View::npos : end;
            }
            if (!cut || cut == View::npos) return false;
            out.emplace_back(text.substr(start, cut-start));
            start = cut;
        }
        out.emplace_back(text.substr(start));
        return true;
    }
};
