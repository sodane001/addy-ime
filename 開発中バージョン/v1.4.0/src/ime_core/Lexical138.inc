    // v1.3.8. Revisit a homophone in the active sentence.
    // ADDY_TUNE lexical138 uses 1 for noun senses, 2 for inflected words,
    // 4 for okurigana and 8 for a concrete noun typed on its own.
    void ReviewLexical138(const std::wstring& reading, const std::wstring& previous,
                          std::vector<CandidateItem>& items, bool learn) {
        const int mode = Tune(L"lexical138",15);
        // A right-click preference prevents automatic changes. Retain any
        // explicit spelling that the okurigana pass had supplied itself.
        if ((mode&4) && !_candPrefs.empty() && !items.empty() && reading.size()<=20) {
            if (const auto pref=_candPrefs.find(reading); pref!=_candPrefs.end()) {
                for (const auto& item:pref->second) {
                    const auto& text=item.first;
                    const int priority=item.second;
                    if (priority==-2 || priority==0 || !AddyNotation138::CanGenerate(reading,text,kTail133)) continue;
                    if (std::none_of(items.begin(),items.end(),[&](const auto& e) { return e.text==text; }))
                        items.push_back(CandidateItem{text,L"表記"});
                }
                return;
            }
        }
        const size_t pos = _clausePos134;
        const auto prefix=UseLeft();
        const bool committed=!prefix.empty();
        if (committed && (pos!=0 || !(mode&1) || prefix.back()!=L'を')) return;
        if (!mode || items.empty() || pos>=_clauseList.size() ||
            _clauseList[pos]!=reading || !_shortText135.empty() ||
            GetTickCount64()-_clauseHintsTick>=120000 || reading.empty() || reading.size()>20 ||
            _numClauses.count(reading) || !_digitHints.empty() || Personal134(reading,learn)) return;
        const auto ordinary=[](const CandidateItem& c) {
            return !(c.isUserWord || c.isAutoEnglish || c.isAutoCorrected ||
                     (c.isLearned && c.annotation!=L"事前学習")) &&
                   c.text.size()<=20 && AddySpan137::Plain(c.text) &&
                   c.annotation!=L"学習" && c.annotation!=L"連想学習" && c.annotation!=L"略語" &&
                   c.annotation!=L"日英混合" && c.annotation!=L"流行・略語" && c.annotation!=L"流行・ネット" && c.annotation!=L"ネット・動画";
        };
        if (!ordinary(items.front())) return;
        const auto& a = items.front().text;
        const bool alone=_clauseList.size()==1 && previous.empty();
        if (!committed && (mode&12) && reading.size()>=2) {
            const auto choice=AddyNotation138::Choose(reading,a,alone,mode,kTail133);
            if (const auto* pair=choice.entry) {
                if (PersonalPart135(reading,learn)) return;
                // Do not expand a proper name or the middle of a compound.
                if (a!=reading && (items.front().annotation==L"人名" || items.front().annotation==L"地名")) return;
                if (!alone) {
                    std::wstring left,right;
                    Around1210(reading,previous,left,right);
                    if ((!left.empty() && AddyLexical138::IsNounChar(left.back())) ||
                        (choice.ending.empty() && !right.empty() &&
                         std::wstring_view(L"、。がをにのはもでとやへ").find(right.front())==std::wstring_view::npos)) return;
                    // A segmenter may have placed the final kana in its own
                    // clause. Never add the same okurigana twice.
                    if (choice.ending.empty() && pos+1<_clauseList.size() && !_clauseList[pos+1].empty() &&
                        pair->after.back()==_clauseList[pos+1].front()) return;
                }
                std::wstring target(pair->after);
                if (!choice.ending.empty()) target+=choice.ending;
                auto found=std::find_if(items.begin(),items.end(),[&](const CandidateItem& e) { return e.text==target; });
                if (found==items.end()) {
                    // Add only a verified spelling of an existing word.
                    // A split noun or a single kana input never invents
                    // a new kanji candidate.
                    if (pair->prefer && !pair->before.empty() && a!=reading)
                        items.insert(items.begin(),CandidateItem{std::move(target),L"表記"});
                    return;
                }
                size_t slot=pair->prefer ? 0 : 1;
                if (slot && items.size()>1 && (items[1].annotation==L"表記" || items[1].text==reading)) ++slot;
                if (static_cast<size_t>(found-items.begin())<=slot || !ordinary(*found)) return;
                if (pair->before.empty() && found-items.begin()>=5) return;
                if (std::all_of(items.begin()+slot,found,ordinary))
                    std::rotate(items.begin()+slot,found,found+1);
                return;
            }
        }
        if (!(mode&3) || (!committed && _clauseList.size()<2) || items.size()<2 ||
            std::none_of(a.begin(),a.end(),AddySpan137::Han)) return;
        for (auto honorific : {L"さん", L"ちゃん", L"くん", L"様", L"君", L"先生"})
            if (a.find(honorific)!=std::wstring::npos) return;

        std::wstring_view options[10]{a};
        const size_t count = (std::min)(std::size(options),items.size());
        for (size_t i=1; i<count; ++i) if (ordinary(items[i])) options[i]=items[i].text;
        std::wstring left,right;
        Around1210(reading,previous,left,right);
        if (left.size()+right.size()+a.size()>96 || (left.empty() && right.empty())) return;
        const size_t offset=left.size();
        left+=a;
        left+=right;
        const auto decision=AddyLexical138::Choose(reading,left,offset,options,count,mode,committed);
        if (!decision.index || PersonalPart135(reading,learn)) return;
        if (!decision.literal || decision.index>=5) {
            // A matching substring is insufficient for a compound. Require
            // a complete dictionary path spelling the proposed clause.
            const auto* paths=SpellingsOf1210(reading);
            if (!paths || std::none_of(paths->all.begin(),paths->all.end(),
                [&](const auto& p) { return p.text==options[decision.index]; })) return;
        }
        std::rotate(items.begin(),items.begin()+decision.index,items.begin()+decision.index+1);
    }
