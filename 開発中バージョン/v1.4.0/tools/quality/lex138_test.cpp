// Focused lexical regression checks. Use an empty profile, keep test
// preferences in memory and never invoke MS-IME or save learning.
#include "../IsolatedTest.h"
#define private public
#include "Dictionary.h"
#undef private
#undef SHGetFolderPathW
#include "../ConvertPart.h"
#include <cstdio>

namespace {
namespace L = AddyLexical138;
namespace N = AddyNotation138;
using View = std::wstring_view;
int checks=0, failures=0;

void Check(bool result, const char* description) {
    ++checks;
    if (result) return;
    ++failures;
    std::fprintf(stderr,"failed: %s\n",description);
}

void Structure() {
    size_t end=0;
    for (const auto& g:L::kGroups) {
        Check(g.first==end && g.count>=2,"contiguous competing forms");
        end+=g.count;
        for (size_t i=g.first; i<end; ++i) {
            const auto& term=L::kForms[i];
            Check(term.first+term.count<=std::size(L::kCues),"cue range");
            const auto word=L::Word(term.surface);
            Check(!word.empty() && L::First(word[0])!=std::end(L::kStems),"stem index");
        }
    }
    Check(end==std::size(L::kForms),"all forms reachable");
    Check(std::is_sorted(std::begin(N::kPairs),std::end(N::kPairs),
        [](const auto& a,const auto& b) { return a.reading<b.reading; }),"sorted spellings");
    for (const auto& p:N::kPairs) {
        Check(N::Find(p.reading,p.before)==&p,"unique spelling pair");
        const bool can=N::CanGenerate(p.reading,p.after,DictionaryEngine::kTail133);
        const bool approved=std::any_of(std::begin(N::kPairs),std::end(N::kPairs),[&](const auto& q) {
            // Two old spellings may share the same generated full form.
            return q.prefer && !q.before.empty() && q.reading!=q.before && q.reading==p.reading && q.after==p.after;
        });
        Check(can==approved,"generated spelling whitelist");
    }
}

void Vocabulary() {
    const auto& table=AddyVocab::merged138.table;
    Check(std::is_sorted(table.begin(),table.end(),[](const auto& a,const auto& b) {
        return View(a.reading)<View(b.reading);
    }),"merged vocabulary order");
    bool alive=false;
    for (const auto& term:AddyVocab::terms138) {
        const auto pair=AddyVocab::Find(term.reading,alive,false,term.reading,0);
        Check(alive && pair.first!=pair.second && View(pair.first->surface)==term.surface,"standalone term");
    }
    const auto exact=AddyVocab::Find(L"きかいてん",alive,false,L"きかいてんの",0);
    Check(alive && exact.first!=exact.second,"technical term preceding a particle");
    const auto overlap=AddyVocab::Find(L"きかいてん",alive,false,L"そうじきかいてん",3);
    Check(alive && overlap.first==overlap.second,"do not split a previous noun");
    const auto suffix=AddyVocab::Find(L"きかいてん",alive,false,L"きかいてんさ",0);
    Check(alive && suffix.first==suffix.second,"do not split a following noun");
}

void Senses() {
    const View noun[]={L"橋を",L"箸を",L"端を"};
    const View same[]={L"箸を",L"橋を"};
    const View verb[]={L"立った",L"経った"};
    Check(L::Choose(L"はしを",L"川の橋を渡って橋を買った",7,noun,3,3).index==1,
          "local predicate after a different homophone");
    Check(!L::Choose(L"はしを",L"川の橋を渡って橋を渡る",7,noun,3,3).index,
          "same noun in two predicates");
    Check(L::Choose(L"はしを",L"箸を買って箸を渡った",5,same,2,3).index==1,
          "local inflection distinguishes handing over and crossing");
    Check(L::Choose(L"たった",L"一年が立った",3,verb,2,2).index==1,"inflected verb");
    Check(!L::Choose(L"はしを",L"川の橋を渡って橋を買った",7,noun,3,2).index,"nouns disabled");
    Check(!L::Choose(L"はしを",L"川の橋を渡って橋を買った",7,noun,1,3).index,"absent alternative");
    Check(!L::Choose(L"はしを",L"橋を渡る",99,noun,3,3).index,"invalid context offset");
    const View suffix[]={L"機に",L"器に"};
    const View integrated[]={L"微分機に",L"微分器に"};
    Check(L::Choose(L"きに",L"微分機にパルスを入れる",2,suffix,2,1).index==1,"split suffix and topic");
    Check(L::Choose(L"びぶんきに",L"微分機にパルスを入れる",0,integrated,2,1).index==1,"joined suffix and topic");
    Check(!L::Choose(L"きに",L"微分機に",2,suffix,2,1).index,"stem alone does not select suffix");
    Check(!L::Choose(L"きに",L"機にパルスを入れる",0,suffix,2,1).index,"topic alone does not select suffix");
    Check(!L::Choose(L"きに",L"微分機にパルスを入れる",2,suffix,2,2).index,"suffixes disabled");
    const View start[]={L"解説した",L"開設した",L"回折した"};
    const View explain[]={L"開設した",L"解説した",L"回折した"};
    Check(L::Choose(L"かいせつした",L"局を解説した",2,start,3,1,true).index==1,"committed object before する");
    Check(L::Choose(L"かいせつした",L"試合の流れを開設した",6,explain,3,1,true).index==1,"contrasting direct object");
    Check(!L::Choose(L"かいせつした",L"局の解説した",2,start,3,1,true).index,"committed topic lacks a direct object");
    Check(!L::Choose(L"かいせつした",L"局を解説した",2,start,1,1,true).index,"do not add new senses");
}

void Preferences(DictionaryEngine& engine) {
    const std::wstring reading=L"ひきてに", old=L"引手に", full=L"引き手に";
    engine._clauseList={reading};
    engine._clausePos134=0;
    engine._clauseHintsTick=GetTickCount64();
    auto check=[&](bool learn) {
        std::vector<CandidateItem> items{{old,L""},{L"弾き手に",L""}};
        engine.ReviewLexical138(reading,L"",items,learn);
        return items;
    };
    auto count=[&](const auto& items, View word) {
        return std::count_if(items.begin(),items.end(),[&](const auto& c) { return c.text==word; });
    };
    const auto baseline=check(false);
    Check(baseline.front().text==full && count(baseline,old)==1,"complete okurigana and preserve old form");
    engine._candPrefs[reading][full]=1;
    Check(count(check(false),full)==1,"retain pinned generated spelling");
    engine._candPrefs[reading][full]=-1;
    Check(count(check(false),full)==1,"retain demoted generated spelling");
    engine._candPrefs[reading][full]=-2;
    Check(!count(check(false),full),"do not restore hidden spelling");
    engine._candPrefs.clear();
    engine._candPrefs[reading][L"無関係"]=1;
    Check(!count(check(false),L"無関係"),"do not synthesize arbitrary preference text");
    engine._candPrefs.clear();
    engine._userDict[reading];
    Check(check(false).front().text==old,"preserve user entry");
    engine._userDict.clear();
    engine._learningDict[reading];
    Check(check(true).front().text==old,"preserve learned entry");
    engine._learningDict.clear();
    engine.SetTuneByName(L"lexical138",0);
    Check(check(false).front().text==old,"all lexical passes disabled");
    engine.SetTuneByName(L"lexical138",15);
    const std::wstring cont=L"かいせつした", context=L"アマチュア無線の局を";
    engine._clauseList={cont};
    engine.SetLeft(context,L"");
    auto committed=[&]() {
        std::vector<CandidateItem> items{{L"解説した",L""},{L"開設した",L""}};
        engine.ReviewLexical138(cont,context,items,true);
        return items.front().text;
    };
    Check(committed()==L"開設した","committed object, surface only");
    engine._candPrefs[cont][L"解説した"]=1;
    Check(committed()==L"解説した","pinned continuation");
    engine._candPrefs.clear();
    engine._learningDict[L"かいせつ"];
    Check(committed()==L"解説した","preserve learned subword");
    engine._learningDict.clear();
    engine.ClearLeft();
}

void Conversion(DictionaryEngine& engine, std::wstring root) {
    if (root.empty()) return;
    if (root.back()!=L'\\') root+=L'\\';
    engine.OpenMappedDictsFromPaths(root+L"addy_dict.bin",root+L"addy_en.bin",root+L"addy_net.bin",
                                    root+L"addy_extra.bin",root+L"addy_lm.bin",root+L"addy_stat.bin");
    Check(engine.HasStatModel(),"statistical dictionary loaded");
    const std::wstring reading=L"ひきてに", full=L"引き手に";
    for (const int preference:{1,-2}) {
        const auto parts=engine.SegmentIntoClauses(reading,false);
        Check(parts.size()==1 && parts.front()==reading,"single noun segment");
        if (parts.size()!=1) break;
        engine._candPrefs[reading][full]=preference;
        engine._lastPrefCheckTick=GetTickCount64();
        const auto items=ConvertPart(engine,0,reading,false,9,true,false,true,true,L"");
        if (preference==1) Check(!items.empty() && items.front().text==full,"final pinned order");
        else Check(std::none_of(items.begin(),items.end(),[&](const auto& c){return c.text==full;}),
                   "final hidden filter");
    }
    engine._candPrefs.clear();
}
} // namespace

int wmain(int argc,wchar_t** argv) {
    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    Structure();
    Vocabulary();
    Senses();
    {
        DictionaryEngine engine;
        Preferences(engine);
        if (argc==2) Conversion(engine,argv[1]);
    }
    CoUninitialize();
    std::printf("lexical138: %d checks, %d failed\n",checks,failures);
    return failures ? 1 : 0;
}
