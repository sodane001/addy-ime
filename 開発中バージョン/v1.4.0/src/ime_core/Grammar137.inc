#include "Grammar138.inc"
    // Reconsider a spelling only in the current, segmented sentence.
    // Keep user decisions, phrase matches and other active corrections.
    void ReviewGrammar137(const std::wstring& reading, const std::wstring& previous,
                          std::vector<CandidateItem>& items, bool learn) const {
        if (ReviewGrammar138(reading,previous,items,learn)) return;
        const size_t pos = _clausePos134;
        if (items.size()<2 || pos>=_clauseList.size() || _clauseList.size()<2 ||
            _clauseList[pos]!=reading || !_shortText135.empty() || !UseLeft().empty() ||
            GetTickCount64()-_clauseHintsTick>=120000 || reading.size()<2 || reading.size()>20 ||
            _numClauses.count(reading) || !_digitHints.empty() || Personal134(reading,learn) ||
            !Tune(L"grammar137",1)) return;
        const auto personal=[](const CandidateItem& item) {
            return item.isUserWord || item.isAutoEnglish || item.isAutoCorrected ||
                   (item.isLearned && item.annotation!=L"事前学習") ||
                   item.annotation==L"学習" || item.annotation==L"連想学習" || item.annotation==L"略語" ||
                   item.annotation==L"日英混合" || item.annotation==L"流行・ネット" || item.annotation==L"ネット・動画";
        };
        if (personal(items.front()) || items.front().text.empty() || items.front().text.size()>20) return;
        if (std::wstring_view(L"よとつみかはうもしのいあたきに").find(reading.front())==std::wstring_view::npos &&
            (reading.size()<4 || reading.find_first_of(L"をがはにで")==std::wstring::npos)) return;
        std::wstring left, right;
        Around1210(reading,previous,left,right);
        const auto next = pos+1<_clauseList.size() ? std::wstring_view(_clauseList[pos+1]) : std::wstring_view{};
        const auto word=AddyGrammar137::Choose(reading,items.front().text,left,right,next);
        if (word.empty() || word==items.front().text || PersonalPart135(reading,learn)) return;
        for (size_t k=1; k<items.size() && (k<7 || word==reading); ++k) {
            if (items[k].text!=word || personal(items[k])) continue;
            std::rotate(items.begin(),items.begin()+k,items.begin()+k+1);
            return;
        }
    }
