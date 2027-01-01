    // A counter is inferred from kana after the sentence has already been
    // decoded. Ignore interpretations that cut through an attested word,
    // e.g. 計算|時間 becomes 系|三時間, or 一番|小さい becomes 一番地|異彩.
    // Explicit digits always keep their original interpretation.
    bool ConflictsWithWord137(const std::wstring& reading, const AddyNum::Phrase& ph,
                              const std::vector<std::wstring>& parts,
                              const std::vector<std::wstring>& surfaces,
                              const std::vector<size_t>& start, int flags) const {
        using V = std::wstring_view;
        using D = MappedStatDict;
        if (!flags || ph.typed || ph.kanji.empty() || ph.begin >= ph.end ||
            ph.end > reading.size() || parts.size() != surfaces.size() ||
            start.size() != parts.size()+1) return false;
        const auto first = std::upper_bound(start.begin(), start.end(), ph.begin);
        const auto last = std::lower_bound(start.begin(), start.end(), ph.end);
        if (first == start.begin() || last == start.end() || last < first) return false;
        const size_t left = size_t(first-start.begin())-1, right = size_t(last-start.begin())-1;
        std::wstring region;
        for (size_t i = left; i <= right; ++i) {
            if (surfaces[i].empty() || surfaces[i].size() > 48) return false;
            region += surfaces[i];
        }
        if (region.find(ph.kanji) != V::npos || (!ph.arabic.empty() && region.find(ph.arabic) != V::npos) ||
            ContainsAnyDigit(region)) return false;
        const V original = region;
        const V before = V(reading).substr(0,ph.begin);
        const V after = V(reading).substr(ph.end);
        if (flags & 1) {
            for (size_t i : {left,right}) {
                if (parts[i].size() > 32) continue;
                if ((ph.begin <= start[i] || ph.begin >= start[i+1]) &&
                    (ph.end <= start[i] || ph.end >= start[i+1])) continue;
                const auto words = WordsOf1210(parts[i], surfaces[i]);
                for (const auto& word : words) {
                    const size_t lo = start[i]+word.start, hi = start[i]+word.end;
                    if (hi < lo+3 || word.surface.size() < 2 || word.wcost > 7000) continue;
                    const bool prefix = lo < ph.begin && ph.begin < hi;
                    const bool suffix = lo < ph.end && ph.end < hi;
                    if (!prefix && !suffix) continue;
                    // A topic particle can quite legitimately introduce a
                    // quantity: みかんも六個, 箱には十個. Reattach は / も
                    // only at a sentence edge or after a separate modifier.
                    if (prefix && ph.begin == lo+1 && lo &&
                        V(L"はもがとのでにを").find(reading[lo]) != V::npos &&
                        V(L"、。！？!?のはをがへ").find(reading[lo-1]) == V::npos) continue;
                    // A detached に before a count is not a case marker if
                    // it follows another particle (すでに二回, etc.).
                    if (suffix && !prefix && lo > ph.begin && reading[ph.begin] == L'に' &&
                        (ph.begin == start[left] || (!before.empty() && before.back() == L'に'))) continue;
                    const auto group = _mappedStat.GroupOf(word.lid);
                    if (group != D::G_NOUN && group != D::G_PROPER && group != D::G_SAHEN &&
                        group != D::G_ADJ && group != D::G_VERB && group != D::G_ADV_NOUN && group != D::G_ADNOMINAL) continue;
                    // A homophone that covers the whole amount from the same
                    // starting point is ambiguous (十大 / 重大). Preserve a
                    // partially overlapping word or a shared numeric prefix.
                    if (lo == ph.begin && (ph.kanji.size() < 3 ||
                        V(word.surface).substr(0,2) != V(ph.kanji).substr(0,2))) continue;
                    if (!std::any_of(word.surface.begin(),word.surface.end(),[](wchar_t c) {
                        return (c >= L'一' && c <= L'鿿') || (c >= L'ァ' && c <= L'ヶ');
                    })) continue;
                    return true;
                }
                if (left == right) break;
            }
        }
        if (!(flags & 2)) return false;
        // Only trust a competing spelling actually supplied by the full
        // sentence. Keep counters when the surrounding words are ambiguous.
        const auto has = [](V s, std::initializer_list<V> words) {
            for (V w : words) if (s.find(w) != V::npos) return true;
            return false;
        };
        const auto begins = [](V s, std::initializer_list<V> words) {
            for (V w : words) if (s.substr(0,w.size()) == w) return true;
            return false;
        };
        const auto ends = [](V s, std::initializer_list<V> words) {
            for (V w : words) if (s.size() >= w.size() && s.substr(s.size()-w.size()) == w) return true;
            return false;
        };
        if (ph.kanji == L"いっぱい" && original.find(L"一杯") != V::npos) {
            if (begins(after,{L"になる",L"になっ",L"にする",L"にして",L"なので",L"だった"})) return false;
            return begins(after,{L"ぶん",L"ずつ",L"あたり",L"につき",L"めの",L"やる",L"やろ",L"おご"}) ||
                (ends(before,{L"こーひー",L"こうちゃ",L"おちゃ",L"びーる",L"わいん",L"らーめん",L"うどん",L"そば",L"ぎゅうどん"}) &&
                 begins(after,{L"で",L"は",L"だけ"}) && has(after.substr(0,14),{L"えん",L"どる",L"ねだん"}));
        }
        if (ph.kanji.size() >= 2 && ph.kanji.back() == L'時' && original.find(L'字') != V::npos) {
            if (ends(before,{L"ごご",L"ごぜん",L"あさ",L"よる",L"ひる",L"れいわ",L"あしたの"}) ||
                begins(after,{L"はん",L"すぎ",L"まえ",L"まで",L"ごろ",L"から",L"いこう"})) return false;
            return begins(after,{L"におさめ",L"にちぢめ",L"にまとめ",L"いない",L"ていどでか"}) ||
                (begins(after,{L"までにま",L"をこえ",L"にへら",L"におさ",L"いじょう"}) &&
                 has(before,{L"もじ",L"ぎょうすう",L"みだし",L"ひょうだい",L"だいめい",L"さくぶん",L"げんこう",L"じすう"}));
        }
        V topic = before;
        while (!topic.empty() && V(L"、。!?！？").find(topic.back()) != V::npos) topic.remove_suffix(1);
        if (!topic.empty() && V(L"はがもの").find(topic.back()) != V::npos) topic.remove_suffix(1);
        else topic = {};
        if (ph.kanji == L"二台" && original.find(L"荷台") != V::npos)
            return begins(after,{L"のにもつ",L"につん",L"にのせ",L"におい",L"からおろ",L"からおち",L"のうえ"}) ||
                (begins(after,{L"でたお",L"でころ",L"からお",L"でくず"}) &&
                 ends(topic,{L"だいしゃ",L"とらっく",L"じてんしゃ",L"けいとら",L"うんぱんしゃ"}));
        if (ph.kanji == L"九歳" && original.find(L"休載") != V::npos)
            return ends(topic,{L"まんが",L"れんさい",L"こらむ",L"ざっし",L"しょうせつ",L"こみっく",L"けいさい"});
        if (ph.kanji == L"十人" && original.find(L"住人") != V::npos)
            return ends(topic,{L"まち",L"むら",L"せかい",L"ものがたり",L"ちいき",L"まんしょん",L"あぱーと",L"へや",L"いえ"}) &&
                   begins(after,{L"にな",L"たち",L"どうし",L"との",L"のかた"});
        if (ph.kanji.size() >= 2 && ph.kanji.back() == L'件' && original.find(L'軒') != V::npos)
            return begins(after,{L"ずつほうもん",L"ずつまわ",L"ずつたずね",L"ずつある",L"ずつはいふ"});
        if (ph.kanji.size() >= 2 && ph.kanji.back() == L'個' && original.find(L'戸') != V::npos)
            return has(before,{L"のうかは",L"のうかが",L"せたいは",L"じゅうたくは",L"じゅうたくが",L"かおくが",L"ぜんこすう"}) &&
                   begins(after,{L"しか",L"いか",L"へい",L"げんしょう",L"ぜんしょう",L"ずつ"});
        if (ends(ph.kanji,{L"以内"}) && original.find(L"いない") != V::npos)
            return has(before,{L"しゅっちょう",L"りょこう",L"るす",L"ふざい",L"かいがい"}) &&
                   begins(after,{L"ので",L"から",L"けど",L"あいだ",L"とき"});
        return false;
    }

#include "Boundaries138.inc"
    // Repair a kana taken as the last particle of one clause when it
    // starts the destination or the verb of the next one. Require two
    // adjacent, identified clauses. Never synthesize an unverified split.
    void RepairBoundary137(const std::wstring& reading, std::vector<std::wstring>& clauses, bool learn) {
        using V = std::wstring_view;
        using G = AddyGrammar137;
        using D = MappedStatDict;
        const int flags = Tune(L"boundary137",3);
        const int extra = Tune(L"boundary138",15);
        if ((!flags && !extra) || clauses.size()<2 || reading.size()<5 || reading.size()>96 ||
            !UseLeft().empty() || !_shortText135.empty() || !_digitHints.empty() ||
            _clauseList!=clauses || _clauseHints.size()!=clauses.size()) return;
        for (size_t i=0;i<clauses.size();++i) {
            const auto& h=_clauseHints[i];
            if (clauses[i].empty() || h.first!=clauses[i] || h.second.empty()) return;
        }
        if (extra && RepairBoundary138(reading,clauses,learn,extra)) return;
        if (!flags || !_numClauses.empty()) return;
        // Select an existing dictionary entry, ignoring personal names.
        auto existing=[&](V key,V name, bool destination, int& cost)->V {
            uint32_t count=0;
            const auto* p=_mappedStat.Lookup(key,count);
            V found;
            for (uint32_t j=0;p && j<count;++j) {
                const auto group=_mappedStat.GroupOf(p[j].lid);
                if (group!=D::G_NOUN && group!=D::G_SAHEN && group!=D::G_PROPER) continue;
                if (p[j].lid>=D::kIdPerson && p[j].lid<=D::kIdPersonLast) continue;
                const V s=_mappedStat.Surface(p[j]);
                if (s.size()<2 || (!name.empty() && s!=name)) continue;
                if (destination && !G::EndsAny(s,{L"店",L"館",L"校",L"学",L"駅",L"園",L"場",L"院",L"屋",L"美術館",L"博物館",L"歯医者",L"図書館"})) continue;
                if (p[j].cost<cost) {cost=p[j].cost;found=s;}
            }
            return found;
        };
        for (size_t i=0;i+1<clauses.size();++i) {
            const auto& r=clauses[i];
            const auto& s=_clauseHints[i].second;
            const auto& next=clauses[i+1];
            const auto& hint=_clauseHints[i+1].second;
            if (r.size()+next.size()>30 || s.size()+hint.size()>40 ||
                r.back()!=s.back() || V(L"はがやとか").find(r.back())==V::npos) continue;
            std::wstring a=r.substr(0,r.size()-1), u=s.substr(0,s.size()-1);
            const V time=u.empty() && i ? V(_clauseHints[i-1].second) : V(u);
            std::wstring b=std::wstring(1,r.back())+next,v;
            if (a.empty()!=u.empty()) continue;
            if ((flags&1) && i+2<clauses.size() && (r.back()==L'は' || r.back()==L'が') &&
                G::EndsAny(time,{L"今日",L"明日",L"明後日",L"昨日",L"今朝",L"今夜",L"今晩",L"週末",L"来週",L"今週",
                                 L"休み",L"休日",L"連休",L"お盆",L"曜日",L"夕方",L"帰り",L"明け",L"放課後",L"午前中",L"午後"}) &&
                G::Begins(clauses[i+2],{L"いく",L"いこう",L"いき",L"いった",L"いって",L"むか",L"よって",L"よろう"}) &&
                G::Begins(_clauseHints[i+2].second,{L"行",L"向",L"寄"})) {
                const V whole=reading;
                if (G::Has(whole,{L"のうぐ",L"のうか",L"のうぎょう",L"はたけ",L"いなか",L"そうこ",L"ぼくじょう"})) continue;
                for (V tail : {L"まで",L"へ",L"に",L""}) {
                    if (!G::Ends(b,tail) || !G::Ends(hint,tail) || b.size()<3+tail.size()) continue;
                    const V key=V(b).substr(0,b.size()-tail.size());
                    int prior=30000,cost=5901;
                    const V place=existing(key,{},true,cost);
                    if (place.empty()) continue;
                    existing(key.substr(1),V(hint).substr(0,hint.size()-tail.size()),false,prior);
                    if (prior<cost+350) continue;
                    v=std::wstring(place)+std::wstring(tail);
                    break;
                }
            }
            if (v.empty() && (flags&2) && !a.empty() && b.size()>=3 && b.size()<=9 &&
                (i+2==clauses.size() || G::Begins(clauses[i+2],{L"。",L"？",L"！",L"、"}))) {
                // Volitional 五段 ending + optional final particle. Both
                // the object's verb frame and an exact verb form must agree.
                for (V tail : {L"かな",L"か",L"よ",L"ね",L""}) {
                    if (!G::Ends(b,tail) || b.size()<tail.size()+3) continue;
                    V form=V(b).substr(0,b.size()-tail.size());
                    if (form.back()!=L'う' || V(L"おこごそとのぼもろ").find(form[form.size()-2])==V::npos) continue;
                    std::wstring chosen;
                    if (!CollocationTable::Get().DecideSecondLemma(u+L"を",b,chosen,nullptr,&a,1) ||
                        chosen.size()<=tail.size() || !G::Ends(chosen,tail)) continue;
                    const V value=V(chosen).substr(0,chosen.size()-tail.size());
                    uint32_t count=0;
                    const auto* tokens=_mappedStat.Lookup(form,count);
                    for (uint32_t j=0;tokens && j<count;++j) {
                        if (_mappedStat.GroupOf(tokens[j].lid)==D::G_VERB &&
                            _mappedStat.Surface(tokens[j])==value) {v=chosen;break;}
                    }
                    if (!v.empty()) break;
                }
            }
            if (v.empty() || a+b!=r+next) continue;
            ReloadUserDictIfChanged();
            if (learn) ReloadLearningIfChanged();
            ReloadCandPrefsIfChanged();
            if (Personal134(r,learn) || Personal134(next,learn) || Personal134(reading,learn) ||
                Personal134(r+next,learn) || (!a.empty() && WordsOf1210(a,u).empty()) ||
                WordsOf1210(b,v).empty()) continue;
            // Do not lose an alternative pinned or learned after a previous
            // recut: that preference is applied to the new candidate list.
            clauses[i+1]=b;
            _clauseHints[i+1]={b,v};
            if (a.empty()) {
                clauses.erase(clauses.begin()+i);
                _clauseHints.erase(_clauseHints.begin()+i);
            } else {
                clauses[i]=a;
                _clauseHints[i]={a,u};
            }
            _clauseList=clauses;
            _clauseHintsTick=GetTickCount64();
            return;
        }
    }
