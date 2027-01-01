// Exercise the actual text service against a minimal TSF context. No desktop
// controls, class registration, keyboard events or personal profile needed.
// Build only through "input.py preview", which isolates paths and IPC names.
#include <windows.h>
#include <msctf.h>
#include <initguid.h>
#include "TextService.cpp"
#include <cstdio>
#include <fstream>

HINSTANCE g_hInst=nullptr;
LONG g_cDllRef=0;

#include "TestContext138.h"

static int count=0,errors=0;
static void expect(bool ok,const char* label,const std::wstring& got=L"") {
    ++count;
    if (!ok) ++errors;
    printf("%s %s %s\n",ok?"ok":"FAIL",label,SettingsManager::WideToUtf8(got).c_str());
}
static bool contains(const std::wstring& path,const std::wstring& text) {
    std::ifstream stream(path.c_str(),std::ios::binary);
    const std::string content{std::istreambuf_iterator<char>(stream),std::istreambuf_iterator<char>()};
    return content.find(SettingsManager::WideToUtf8(text))!=std::string::npos;
}

static void test(AddyTextService& s,Context& first,Context& second) {
    const auto query=[&](const wchar_t* raw,const wchar_t* reading,const wchar_t* pending=L"") {
        s.ResetState();
        s._readingKana=reading;
        s._rawAscii=raw;
        s._romajiBuf=pending;
        s.RunAutoConvertNow();
    };
    const auto show=[&](const wchar_t* text,const char* name) {
        const auto shown=s.CurrentCompositionText();
        expect(s.HasActiveCandidates() && shown==text,name,shown);
    };
    s.SetLastContext(&first);
    s._dict.EnsureLoaded(g_hInst);
    {
        Addy::Engine engine;
        engine.EnsureLoaded(g_hInst);
        const auto& dict = engine.GetDictionary();
        expect(dict.HasWordLists() && dict.HasModels(), "Addy dictionary and model files");
        std::vector<MappedCandEntry> hits;
        expect(dict.Japanese().Lookup(L"はし", hits, 32) &&
               std::any_of(hits.begin(), hits.end(), [](const auto& x) { return x.text == L"橋"; }) &&
               std::any_of(hits.begin(), hits.end(), [](const auto& x) { return x.text == L"箸"; }),
               "Addy dictionary exact alternatives");
        hits.clear();
        expect(dict.Japanese().LookupPrefix(L"ぎんこ", hits, 8) && !hits.empty(), "Addy dictionary prefix");
        expect(dict.English().ContainsLowerAscii("computer"), "Addy English lookup");
        expect(dict.Network().TotalEntries() && dict.Extra().TotalEntries(), "Addy network and extra");
    }
    const auto follow=[&](const wchar_t* text,const wchar_t* prev,const wchar_t* raw,
                          const wchar_t* kana,const wchar_t* want) {
        s._said.clear();
        s.NoteCommit(&first,prev,text,L"");
        query(raw,kana);
        show(want,"single preview");
        s.StartClauseConversion(&first);
        show(want,"explicit conversion");
    };
    follow(L"写真を",L"しゃしんを",L"toru",L"とる",L"撮る");
    follow(L"休みを",L"やすみを",L"toru",L"とる",L"取る");
    follow(L"銀行の",L"ぎんこうの",L"kouza",L"こうざ",L"口座");
    follow(L"英語の",L"えいごの",L"kouza",L"こうざ",L"講座");
    follow(L"ピアノの演奏を",L"ぴあののえんそうを",L"kiita",L"きいた",L"聴いた");
    s._said.clear();
    // Repeated readings need both the words on the right and their own
    // positions. Starting a new sentence must discard those choices.
    const auto sentence=[&](const wchar_t* raw,const wchar_t* kana,const wchar_t* want) {
        query(raw,kana);
        show(want,"Addy whole sentence preview");
        s.StartClauseConversion(&first);
        show(want,"Addy whole sentence Space");
    };
    sentence(L"kinohashiwowatattehashiwokatta",L"きのはしをわたってはしをかった",L"木の橋を渡って箸を買った");
    sentence(L"hashiwowatattehashiwowataru",L"はしをわたってはしをわたる",L"橋を渡って橋を渡る");
    sentence(L"futarihaireru",L"ふたりはいれる",L"二人入れる");
    sentence(L"renrakunai",L"れんらくない",L"連絡ない");
    sentence(L"hashiwokau",L"はしをかう",L"箸を買う");
    sentence(L"hashiwowataru",L"はしをわたる",L"橋を渡る");
    query(L"shinbun",L"しんぶ",L"n");
    show(L"新聞","pending n");
    expect(s._previewReading==L"しんぶん","pending n reading",s._previewReading);
    s.OnCandidateContextAction(0,1);
    show(L"新聞","preview pin");
    const auto prefs=SettingsManager::GetCandPrefsPath();
    expect(contains(prefs,L"しんぶん\t新聞\t") && !contains(prefs,L"しんぶ\t新聞\t"),"pin key");
    s.OnCandidateClicked(0);
    expect(s._lastCommittedReading==L"しんぶん" && s._lastCommittedSurface==L"新聞",
           "clicked reading",s._lastCommittedReading);
    std::wstring text,kana;
    s.Said(text,kana);
    expect(kana==L"しんぶん" && text==L"新聞","next context",kana);
    s._dict.AdjustCandidatePref(L"しんぶん",L"新聞",0);
    s.SetLastContext(&second);
    s.Said(text,kana);
    expect(text.empty() && s.PreviousCommit(&second).empty(),"new input field");
    s.SetLastContext(&first);
    s._lastCommitTick-=180001;
    s.Said(text,kana);
    expect(text.empty() && s.PreviousCommit(&first).empty(),"three minute limit");
    s.NoteCommit(&first,L"きんじょの",L"近所の",L"kinjono");
    query(L"kouen",L"こうえ",L"n");
    show(L"公園","context and pending n");
    expect(s._readingKana==L"こうえ" && s._romajiBuf==L"n","preview leaves pending n editable");
    s._romaji.Feed(L'a',s._romajiBuf,s._readingKana,L"jp",false);
    expect(s._readingKana==L"こうえな","continue after preview",s._readingKana);
    s.ResetState();
    s._said.clear();
    query(L"ashitahayasumimasen",L"あしたはやすみませ",L"n");
    show(L"明日は休みません","sentence with pending n");
    s.DoCommitComposition(0,&first);
    expect(s._lastCommittedReading==L"あしたはやすみません","sentence reading after Enter",s._lastCommittedReading);
    s.NoteCommit(&first,L"くぎり。",L"区切り。",L"");
    s.Said(text,kana);
    expect(text.empty() && s.PreviousCommit(&first).empty(),"sentence boundary");
    s.NoteCommit(&first,L"しゃしんを",L"写真を",L"");
    s.Said(text,kana);
    expect(text==L"写真を" && kana==L"しゃしんを","discard previous sentence",text);
    const auto move=[&](std::wstring_view before,bool stays,const char* reason,
                        LONG limit=16,bool boundary=true,bool canRead=true) {
        s.ResetState();
        s._said.clear();
        s.NoteCommit(&first,L"しゃしん",L"写真",L"shashin");
        s.NoteCommit(&first,L"を",L"を",L"wo");
        first.boundary=boundary;
        Range pos(before,limit,canRead);
        s.CheckSaid(0,&first,&pos);
        s.Said(text,kana);
        const bool matched=text==std::wstring(L"写真")+DictionaryEngine::kPiece+L"を";
        expect((stays?matched:text.empty()) && pos.begin==pos.end && pos.refs==1,reason,text);
    };
    move(L"旅行の写真を",true,"two consecutive commits at same caret");
    move(L"休みを",false,"same final particle at different caret");
    move(L"を",false,"only particle remains at field start");
    move(L"",false,"cursor at field start");
    move(L"",true,"host with inaccessible start",16,false);
    move(L"旅行の写真を",true,"host limits text range",1);
    move(L"旅行の写真を",true,"host declines text access",16,true,false);
    s._said.clear();
    first.boundary=true;
    const std::wstring longWord=L"あいうえおかきくけこさしすせそたちつてと";
    s.NoteCommit(&first,longWord,longWord,L"");
    s.NoteCommit(&first,L"を",L"を",L"wo");
    {
        const auto full=longWord+L"を";
        Range pos(full);
        s.CheckSaid(0,&first,&pos);
        expect(s._said.size()==2,"bounded check over two long pieces");
        const auto changed=longWord.substr(0,18)+L"なにを";
        Range moved(changed);
        s.CheckSaid(0,&first,&moved);
        expect(s._said.empty(),"changed tail of previous long piece");
    }
    first.boundary=false;
    expect(Range::live==0,"released clones and start ranges");
    const auto choose=[&](int reason,bool partial) {
        s.ResetState();
        s._said.clear();
        s.NoteCommit(&first,L"たんとうの",L"担当の",L"tantouno");
        ITfContext* at=reason==2 ? &second : &first;
        s.SetLastContext(at);
        if (reason==1 || reason==4) {
            BOOL eaten=FALSE;
            s.OnTestKeyDown(at,reason==1?VK_RETURN:VK_LEFT,0,&eaten);
        } else if (reason==3) s._lastCommitTick-=180001;
        ClauseSegment name{L"いとうさんは",{{L"伊藤さんは"},{L"伊東さんは"}}};
        name.Filled();
        name.selected=1;
        s._isClauseMode=true;
        s._clauses={name};
        s._readingKana=name.reading;
        if (partial) {
            s._clauses.push_back({L"くる",{{L"来る"}}});
            s._readingKana+=L"くる";
            s.DoCommitPartialClauses(0,at);
        } else s.DoCommitComposition(0,at);
        const auto& entries=s._lastLearnedEntries;
        const auto got=entries.empty()?L"(no learning)":entries.front().prevCtx;
        const bool ok=entries.size()==1 && got==(reason==0?L"担当の":L"");
        const char* why[]={"same sentence","Enter","other field","timeout","arrow"};
        expect(ok,why[reason],got);
        s._dict.AdjustCandidatePref(name.reading,L"",0);
        s.SetLastContext(&first);
    };
    for (bool partial:{false,true}) for (int reason=0;reason<5;++reason) choose(reason,partial);
    s.ResetState();
    s._said.clear();
    s._isClauseMode=true;
    s._clauses={{L"いちだいきゅうしゃに",{{L"一代休者に"},{L"一台休車に",L"文脈"}}}};
    s.OnCandidateContextAction(1,1);
    expect(s._clauses[0].CurrentText()==L"一台休車に" && s._clauses[0].shown==L"一台休車に",
           "retain generated spelling after pin",s.CurrentCompositionText());
    expect(s._dict.fallbackUsed>0,"isolated local engine");
}
int wmain() {
    const auto* data=_wgetenv(L"ADDY_DATA");
    if (!data || std::wstring(data).find(L"server-")==std::wstring::npos ||
        SettingsManager::GetDataDir()!=std::wstring(data)+L"\\AddyIME") return 99;
    CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED);
    g_hInst=GetModuleHandleW(nullptr);
    Context a,b;
    {
        AddyTextService s;
        test(s,a,b);
    }
    expect(a.refs==1 && b.refs==1 && !g_cDllRef,"released contexts");
    CoUninitialize();
    printf("%d of %d text service checks failed\n",errors,count);
    return errors;
}
