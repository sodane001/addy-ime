    // A quantity predicate can distinguish a noun from a verb fragment.
    // Require both the learned noun reading and an incompatible inflection:
    // the godan continuative before ない or a negative in ず before 足りる.
    std::wstring Quantity138(const std::wstring& reading, const std::wstring& text,
                             const std::wstring& previous) const {
        using V=std::wstring_view;
        using G=AddyGrammar138;
        const auto i=_clausePos134;
        if (reading.size()>16 || i>1 || (i && !G::Is(previous,{L"まだ",L"もう",L"ちょっと",L"全然",L"今",L"今は",L"今日",L"今日は"}))) return {};
        V key=reading, surface=text, tail;
        const auto n=key.rfind(L"ない");
        if (n!=V::npos && n>=2 && G::Is(key.substr(n),{L"ない",L"ないの",L"ないね",L"ないよ",L"ないよね",L"ないかな",L"ないかも"}) &&
            G::Ends(surface,key.substr(n))) {
            tail=key.substr(n);
            key.remove_suffix(tail.size());
            surface.remove_suffix(tail.size());
        } else if (i+1>=_clauseList.size() ||
                   !G::Begins(_clauseList[i+1],{L"たりる",L"たりない",L"たりそう",L"たりて",L"ある",L"ない",L"ほしい",L"ちょうだい"})) return {};
        if (key.size()<2 || key.size()>8 || surface.size()<2 || surface==key ||
            surface.back()!=key.back() || V(L"いきぎしちびみりず").find(key.back())==V::npos) return {};
        struct Entry { V reading, word; };
        static constexpr Entry nouns[] = {
#include "Grammar138NounsLookup.inc"
        };
        const auto it=std::lower_bound(std::begin(nouns),std::end(nouns),key,
            [](const Entry& e, V k) {return e.reading<k;});
        if (it==std::end(nouns) || it->reading!=key || it->word==surface) return {};
        const bool zu=key.back()==L'ず';
        if (zu) { key.remove_suffix(1); surface.remove_suffix(1); }
        uint32_t count=0;
        const auto* tokens=_mappedStat.Lookup(key,count);
        bool verb=false;
        for (uint32_t j=0;tokens && j<count;++j) {
            if (_mappedStat.Surface(tokens[j])!=surface) continue;
            const auto id=tokens[j].lid;
            const auto group=_mappedStat.GroupOf(id);
            if (group!=MappedStatDict::G_VERB || (!zu && (!StatLattice::GodanVerb(id) || !StatLattice::RenyouVerb(id)))) return {};
            verb=true;
        }
        return verb ? std::wstring(it->word)+std::wstring(tail) : std::wstring();
    }

    // Re-evaluate just the inflection, particle or counter. Do not let
    // the context of one IPC request leak into a separate conversion.
    bool ReviewGrammar138(const std::wstring& reading, const std::wstring& previous,
                          std::vector<CandidateItem>& items, bool learn) const {
        int mode = Tune(L"grammar138",2047);
        // ConvertClause can rebuild a single clause after the sentence
        // snapshot has been discarded. Recreate only an explicit, valid
        // counter pin. The final preference pass handles the ordering.
        if ((mode&32) && !_candPrefs.empty() && !items.empty() && _digitHints.empty() && reading.size()<=28) {
            const auto pref=_candPrefs.find(reading);
            if (pref!=_candPrefs.end()) for (const auto& p:pref->second) {
                if (p.second<=0 || p.first.size()>28) continue;
                if (std::any_of(items.begin(),items.end(),[&](const CandidateItem& c){return c.text==p.first;})) break;
                if (std::any_of(items.begin(),items.end(),[&](const CandidateItem& c) {
                        return !c.isAutoEnglish && !c.isAutoCorrected && !c.isUserWord &&
                               AddyCounter138::CanRestore(reading,c.text,p.first);
                    })) {
                    items.push_back(CandidateItem{p.first,L"固定"});
                    return true;
                }
            }
        }
        if (!mode || items.empty() || reading.size()<2 || reading.size()>28 ||
            _clausePos134>=_clauseList.size() || _clauseList[_clausePos134]!=reading ||
            GetTickCount64()-_clauseHintsTick>=120000 || !_shortText135.empty() ||
            !UseLeft().empty() || !_digitHints.empty() || (_clauseList.size()==1 && !previous.empty()) ||
            items.front().text.empty() || items.front().text.size()>28) return false;
        if (_clausePos134) mode &= ~1024;
        if (_clausePos134>1) mode &= ~512;
        const bool counter=(mode & 32) && AddyCounter138::Possible(items.front().text);
        const bool split=(mode & 32) && _clausePos134 && AddyGrammar138::Starts(reading,L"そく") &&
            !previous.empty() && previous.find_first_not_of(L"一二三四五六七八九十")==std::wstring::npos &&
            std::wstring_view(L"足速則").find(items.front().text[0])!=std::wstring_view::npos;
        if (!counter && _numClauses.count(reading)) return false;
        std::wstring word;
        if (!counter && !split && (mode & 128)) word=Quantity138(reading,items.front().text,previous);
        if (!counter && !split && word.empty() && !AddyGrammar138::Relevant(reading,items.front().text,mode)) return false;
        const auto personal=[](const CandidateItem& c,bool literal=false) {
            return c.isUserWord || c.isAutoEnglish || c.isAutoCorrected ||
                   (c.isLearned && c.annotation!=L"事前学習") ||
                   c.annotation==L"学習" || c.annotation==L"連想学習" || c.annotation==L"略語" ||
                   c.annotation==L"日英混合" || (!literal && (c.annotation==L"人名" || c.annotation==L"地名"));
        };
        // A preference on this exact reading is applied after all generated
        // candidates are present. Suppressing generation would lose pins on
        // a spelling that exists only after the context check.
        const bool possiblePlace=counter && std::wstring_view(L"件軒").find(items.front().text[
            items.front().text.find_first_not_of(L"一二三四五六七八九十百千万")])!=std::wstring_view::npos;
        if (personal(items.front(),possiblePlace && items.front().annotation==L"地名") ||
            _userDict.count(reading) || (learn && _learningDict.count(reading))) return false;
        bool counted=false;
        if (word.empty()) {
            std::wstring left,right;
            Around1210(reading,previous,left,right);
            // Some counts are dictionary place names, too. Allow the
            // numeric reading only with an explicit particle and a
            // supported noun, never before a geographical designation.
            counted=possiblePlace && AddyGrammar138::EndsAny(left,{L"が",L"も",L"は",L"を",L"から",L"約",L"合計"}) &&
                    !AddyGrammar138::Begins(right,{L"駅",L"町",L"村",L"市",L"通り",L"公園",L"交差点",L"丁目",
                                                  L"に住",L"に行",L"へ行",L"から",L"方面",L"地区"});
            if (!counted && items.front().annotation==L"地名") return false;
            if (split) {
                // The numeral can be its own clause. Verify that exact number
                // and use only an existing candidate for the following そく.
                const auto& number=_clauseList[_clausePos134-1];
                unsigned long long value=0;
                if (!AddyGrammar138::Ends(left,previous) || Personal134(number,learn) ||
                    !AddyCounter138::Parsed(number+reading,previous,L'速',value)) return false;
                left.resize(left.size()-previous.size());
                word=items.front().text;
                if (word[0]==L'則' && AddyGrammar138::Has(left,{L"数学",L"計算",L"算数",L"演算"})) return false;
                const auto unit=AddyCounter138::Choose(L'速',value,AddyGrammar138::SincePause(left),word.substr(1)+right);
                if (!unit) return false;
                word[0]=unit;
            } else {
                word=counter ? AddyCounter138::Better(reading,items.front().text,left,right)
                             : AddyGrammar138::Better(reading,items.front().text,left,right,mode);
                if (counter && word.empty() && AddyCounter138::ParticleNi(reading,items.front().text) &&
                    AddyGrammar138::EndsAny(left,{L"日",L"曜",L"週",L"月",L"年",L"時間",L"分",L"まで",L"休み",
                                                L"一人",L"一箱",L"一袋",L"一パック"}) &&
                    !AddyGrammar138::EndsAny(left,{L"毎日",L"毎週",L"毎月",L"毎年",L"毎分",L"毎時間",L"本日",L"本年"}) &&
                    !PersonalPart135(reading,learn)) {
                    auto alternative=items.front().text;
                    alternative[0]=L'に';
                    if (std::none_of(items.begin(),items.end(),[&](const auto& c){return c.text==alternative;})) {
                        const auto pos=_candPrefs.count(reading) ? items.size() : std::min<size_t>(2,items.size());
                        items.insert(items.begin()+pos,CandidateItem{std::move(alternative),L"助詞＋数詞"});
                    }
                }
            }
        }
        if (word.empty() || word==items.front().text || PersonalPart135(reading,learn)) return false;
        auto it=std::find_if(items.begin(),items.end(),[&](const CandidateItem& c){return c.text==word;});
        if (it!=items.end()) {
            // A kana auxiliary (みる) can already be in the list as a
            // dictionary name. Reuse its literal reading in this grammatical
            // role. Registered words and actual learning are still protected.
            const bool literal=(word==reading && (it->annotation==L"人名" || it->annotation==L"地名")) ||
                               (counted && it->annotation==L"地名");
            if (personal(*it,literal)) return false;
            if (literal) it->annotation=L"文脈";
            std::rotate(items.begin(),it,it+1);
        } else {
            if (split || (!counter && word!=reading && WordsOf1210(reading,word).empty())) return false;
            items.insert(items.begin(),CandidateItem{std::move(word),L"文脈"});
        }
        return true;
    }
