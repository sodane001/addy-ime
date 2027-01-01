// Addy IME v1.3.8 grammar and short phrase regression tests.
// C++17, UNICODE, -I src/ime_core -I tools. Pass a dictionary directory.
// Optional second argument --rank137 disables the new ranking model.
// Keep this include first. All preferences and test words use a new folder.
#include "IsolatedTest.h"
#include "Dictionary.h"
#include "ConvertPart.h"
#include <algorithm>
#include <cstdio>
#include <string>
#include <utility>
#include <vector>

using W = std::wstring;
using Strings = std::vector<W>;
static int checked=0, failures=0;
static bool previousRank=false;

static std::string utf8(const W& s) {
    const int n=WideCharToMultiByte(CP_UTF8,0,s.data(),int(s.size()),nullptr,0,nullptr,nullptr);
    std::string out(n,'\0');
    if (n) WideCharToMultiByte(CP_UTF8,0,s.data(),int(s.size()),out.data(),n,nullptr,nullptr);
    return out;
}
static void check(bool ok, const char* name, const W& reading={}, const W& got={}) {
    ++checked;
    if (!ok) {
        ++failures;
        std::fprintf(stderr,"FAILED %s %s -> %s\n",name,utf8(reading).c_str(),utf8(got).c_str());
    }
}

struct Conversion {
    W text;
    Strings clauses;
    std::vector<Strings> choices;
    bool has(size_t i,const W& word) const {
        if (i>=choices.size()) return false;
        const auto& list=choices[i];
        return std::find(list.begin(),list.end(),word)!=list.end();
    }
};

static Conversion space(DictionaryEngine& e,const W& r,bool learn=true) {
    Conversion result;
    result.clauses=e.SegmentIntoClauses(r,false,learn);
    W prev,joined;
    for (size_t i=0;i<result.clauses.size();++i) {
        const auto& clause=result.clauses[i];
        joined+=clause;
        auto list=ConvertPart(e,i,clause,false,9,true,learn,true,true,prev);
        result.choices.emplace_back();
        for (const auto& item:list) result.choices.back().push_back(item.text);
        prev=list.empty() ? clause : list.front().text;
        result.text+=prev;
    }
    check(joined==r,"lossless segmentation",r,joined);
    return result;
}

static void expect(DictionaryEngine& e,const W& r,const W& word,bool learn=true) {
    const auto got=space(e,r,learn);
    check(got.text==word,"first candidate",r,got.text);
}

static void shortPairs(const W& dir) {
    MappedStatDict model;
    if (!model.Open(dir+L"addy_stat.bin")) { check(false,"stat model"); return; }
    AddyShortPhrase phrases;
    if (!phrases.Open(dir+L"addy_short.bin")) { check(false,"short dictionary"); return; }
    const auto phrase=[&](const wchar_t* r){return phrases.Find(r,31,3,6).text;};
    check(phrase(L"あたまをかくした")==L"頭を隠した","kana stem does not consume another verb");
    check(phrase(L"かぶをかいましている")==L"株を買い増している","progressive form of increase");
    check(phrase(L"かぶをかいましたか")!=L"株を買い増したか","polite verb collision");
    check(phrase(L"えらぶといい")==L"選ぶといい","advice");
    check(phrase(L"えらぶといいました")==L"選ぶと言いました","quoted speech");
    check(phrase(L"えらぶといい、")==L"選ぶと言い、","quote before a comma");
    using P=AddyShortPair136;
    for (auto v:std::vector<std::pair<W,W>>{
        {L"がめんくらいね",L"画面暗いね"},
        {L"がめんくらくなった！",L"画面暗くなった！"},
        {L"あしもとくらかった",L"足元暗かった"},
        {L"れんらくたった",L"連絡絶った"},
        {L"れんらくたって",L"連絡絶って"}}) {
        const auto on=P::Find(v.first,model,6);
        check(on.text==v.second,"learned predicate",v.first,on.text);
        check(P::Find(v.first,model,0).text.empty(),"disabled learned pairs",v.first);
        check(P::Find(v.first,model,256).text.empty(),"minimum evidence",v.first);
    }
    for (const auto* r:{L"しょくじした",L"しょくじして",L"しょくじします",L"しょくじしました",
                       L"しょくじしたい",L"おとはいらない",L"さとうはいれない",L"かきあげた",
                       L"さかなかった",L"がめんくらいもの",L"がめんくらります",L"れんらくたる"}) {
        const auto got=P::Find(r,model);
        check(got.text.empty(),"reject competing predicate or invalid ending",r,got.text);
    }
}

static void contexts() {
    using C=AddyCounter138;
    check(C::Better(L"にけんも",L"二件も",L"薬局が",L"ある")==L"二軒も","shop counter");
    check(C::Better(L"にそくに",L"二足に",L"ギアを",L"入れる")==L"二速に","gear");
    check(C::Better(L"さんそくで",L"三足で",L"",L"発進する")==L"三速で","starting gear");
    check(C::Better(L"にそくで",L"二足で",L"",L"走る").empty(),"no gear evidence");
    check(C::Better(L"よんそく",L"四速",L"",L"歩行")==L"四足","gait");
    check(C::Better(L"にそく",L"二速",L"革靴を",L"磨く")==L"二足","pairs of shoes");
    check(C::Better(L"さんぞく",L"三足",L"ギアを",L"に入れる").empty(),"keep voiced zoku");
    check(C::Better(L"ひとあし",L"一足",L"",L"で発進").empty(),"keep wago ashi");
    check(C::CanRestore(L"にそくで",L"二足で",L"二速で"),"gear pin");
    check(C::ParticleNi(L"にじゅうけんも",L"二十件も"),"particle and count");
    check(C::CanRestore(L"にじゅうけん",L"二十件",L"に十件"),"particle and count pin");
    check(!C::CanRestore(L"にじゅうけん",L"二十件",L"に十軒"),"particle pin keeps the counter");
    check(!C::ParticleNi(L"にじゅうけん",L"二十回"),"particle check preserves pronunciation");
    check(!C::ParticleNi(L"にじゅういっけん",L"二十一件"),"do not reassign other quantities");
    check(!C::ParticleNi(L"20けん",L"二十件"),"do not reassign typed digits");
    check(!C::CanRestore(L"さんぞく",L"三足",L"三速"),"gear pin preserves voicing");
    check(C::Better(L"いっかいに",L"一階に",L"受講時間は",L"つき平均")==L"一回に","amount per session");
    check(C::Better(L"にかいで",L"二回で",L"体育館の",L"集合")==L"二階で","floor after a building");
    check(C::Better(L"にじゅうだい",L"二十台",L"運転手は",L"です")==L"二十代","age of person");
    check(C::Better(L"にじゅうだい",L"二十台",L"自動車が",L"あります").empty(),"count of vehicles");
    check(C::Better(L"にけん",L"二軒",L"店からの通報が",L"あった")==L"二件","report counter");
    check(C::Better(L"にかい",L"二階",L"ボタンを",L"押す")==L"二回","repetition");
    check(C::Better(L"にかい",L"二回",L"ビルの",L"の窓から")==L"二階","floor");
    check(C::Better(L"よんしゅう",L"四週",L"校庭を",L"走った")==L"四周","lap");
    check(C::Better(L"にじゅうじまで",L"二十時まで",L"文字数は",L"です")==L"二十字まで","length limit");
    check(C::Better(L"じゅうじ",L"十字",L"漢字の試験は",L"開始")==L"十時","starting time");
    check(C::Better(L"にこ",L"二個",L"空き家が",L"ある")==L"二戸","household");
    check(C::Better(L"さんげん",L"三軒",L"事故が",L"あった").empty(),"keep voiced gen");
    check(C::Better(L"さんがい",L"三階",L"ボタンを",L"押す").empty(),"keep voiced gai");
    check(C::Better(L"にけん",L"四件",L"民家が",L"焼けた").empty(),"no replacement of numeral");
    check(C::Better(L"2けん",L"2件",L"民家が",L"焼けた").empty(),"half width input");
    check(C::Better(L"２けん",L"２件",L"民家が",L"焼けた").empty(),"full width input");
    check(C::CanRestore(L"にとう",L"二棟",L"二頭"),"pin animal counter");
    check(C::CanRestore(L"にけんも",L"二件も",L"二軒も"),"pin counter with exact suffix");
    check(!C::CanRestore(L"にけんも",L"二件も",L"二軒を"),"reject substituted suffix");
    check(!C::CanRestore(L"にけん",L"二件",L"三軒"),"reject substituted number");
    check(!C::CanRestore(L"にけん",L"二件",L"二階"),"reject different counter sound");
    check(!C::CanRestore(L"さんげん",L"三軒",L"三件"),"reject changed voicing");
    using G=AddyGrammar138;
    check(G::Better(L"いけなかった",L"行けなかった",L"見ないと",L"",2)==L"いけなかった","necessity");
    check(G::Better(L"いけない",L"行けない",L"車がないと",L"",2).empty(),"conditional travel");
    check(G::Better(L"いけない",L"行けない",L"一人じゃ",L"",2).empty(),"inability to go alone");
    check(G::Better(L"たった",L"立った",L"出発から一時間",L"",8)==L"経った","elapsed time");
    check(G::Better(L"たって",L"立って",L"一時間",L"待つ",8).empty(),"standing");
    check(G::Better(L"ない",L"内",L"連絡",L"よ",1)==L"ない","missing item");
    check(G::Better(L"ない",L"内",L"時間",L"",1).empty(),"within a time limit");
    check(G::Better(L"ない",L"内",L"カップ",L"の水",1).empty(),"inside a container");
    check(G::Better(L"ない",L"内",L"連絡",L"",0).empty(),"disabled grammar");
    check(G::Better(L"はじめて",L"初めて",L"",L"三年になります",256)==L"始めて","elapsed duration");
    check(G::Better(L"はじめて",L"初めて",L"",L"三時間を切った",256).empty(),"time as object");
    check(G::Better(L"はじめてきた",L"始めてきた",L"制服を",L"",256)==L"初めて着た","first wear");
    check(G::Better(L"はじめてきた",L"始めてきた",L"会場に",L"",256)==L"初めて来た","first arrival");
    check(G::Better(L"はじめてきた",L"始めてきた",L"桜が咲き",L"",256).empty(),"gradual beginning");
    check(G::Better(L"はじめてきた",L"始めてきた",L"",L"",256).empty(),"ambiguous without a location");
    check(G::Better(L"おいて",L"置いて",L"総会に",L"重要な",256)==L"おいて","meeting scope");
    check(G::Better(L"おいて",L"置いて",L"会社に",L"もらえますか",256).empty(),"placement request");
    check(G::Better(L"おいて",L"おいて",L"器を台の上に",L"数える",256)==L"置いて","physical place");
}

static void units() {
    auto has=[](const W& reading,const W& expected,bool typed=false) {
        const auto phrases=typed ? AddyNum::FindTypedPhrases(reading,true) : AddyNum::FindNumberPhrases(reading);
        for (const auto& phrase:phrases)
            if (phrase.kanji==expected && phrase.typed==typed) return true;
        return false;
    };
    check(has(L"ごびっとのせいすう",L"五ビット"),"integer width");
    check(has(L"ひともじはさんばいと",L"一文字"),"bytes per character");
    check(has(L"ふたもじでよんばいと",L"二文字"),"bytes for two characters");
    check(!has(L"こうていでひともじをつくる",L"一文字"),"formation on a school ground");
    check(!has(L"ひともじはにばいとする",L"一文字"),"ratio rather than storage width");
    check(has(L"へっだーはにばいと",L"二バイト"),"header length");
    check(has(L"いちてらばいと",L"一テラバイト"),"storage unit");
    check(has(L"8ぎがばいと",L"8ギガバイト",true),"typed storage unit");
    check(has(L"16びっとのせいすう",L"16ビット",true),"typed bit width");
    check(!has(L"でーたりょうをにばいとする",L"二バイト"),"multiplication");
    check(!has(L"ほうかごにばいと",L"二バイト"),"part-time work");
    check(!has(L"にちようにばいとがある",L"二バイト"),"particle before part-time work");
    check(!has(L"ここにびっとをついかする",L"二ビット"),"particle before bit");
    check(!has(L"ごびっと",L"五ビット"),"unqualified proper name");
}

static void conversion(DictionaryEngine& e) {
    for (const auto* ending:{L"した",L"して",L"します",L"しました",L"したい"})
        expect(e,W(L"しょくじ")+ending,W(L"食事")+ending);
    expect(e,L"おとはいらない",L"音はいらない");
    expect(e,L"さとうはいれない",L"砂糖は入れない");
    expect(e,L"かきあげた",L"書き上げた");
    expect(e,L"さかなかった",L"咲かなかった");
    expect(e,L"あしもとくらい",L"足元暗い");
    expect(e,L"がめんくらいね",L"画面暗いね");
    expect(e,L"れんらくたった",L"連絡絶った");
    expect(e,L"おかずたりる",L"おかず足りる");
    expect(e,L"じかんない",L"時間内");
    expect(e,L"かっぷないのみず",L"カップ内の水");
    expect(e,L"よやくしなきゃいけなかった",L"予約しなきゃいけなかった");
    expect(e,L"でんしゃでいけなかった",L"電車で行けなかった");
    expect(e,L"ねむいしさ",L"眠いしさ");
    expect(e,L"きちょうなしさをえた",L"貴重な示唆を得た");
    expect(e,L"きのうかいけんがあった",L"昨日会見があった");
    expect(e,L"さいずがあっている",L"サイズが合っている");
    expect(e,L"ぎんこうによってはやすみです",L"銀行によっては休みです");
    expect(e,L"ゆうびんきょくによってはいけない",L"郵便局に寄ってはいけない");
    expect(e,L"でんしれんじにはいれないで",L"電子レンジには入れないで");
    expect(e,L"このじょうほうはさいとにはいれないでください",L"この情報はサイトには入れないでください");
    expect(e,L"おかあさんじゃいけなかった",L"お母さんじゃ行けなかった");
    expect(e,L"このじょうだんはわかものにもうける",L"この冗談は若者にも受ける");
    expect(e,L"そうだんまどぐちをもうけます",L"相談窓口を設けます");
    expect(e,L"ひとばんじゅうでんきがついていた",L"一晩中電気がついていた");
    expect(e,L"ひとばんじゅうでんした",L"一晩充電した");
    expect(e,L"ひとばんじゅうでんきにつないだ",L"一晩充電器につないだ");
    expect(e,L"ひとばんじゅうでんきがとまった",L"一晩充電器が止まった");
    expect(e,L"いちにちじゅうでんきをかりた",L"一日充電器を借りた");
    expect(e,L"らくらいでひとばんじゅうでんきがつかえなかった",L"落雷で一晩中電気が使えなかった");
    const auto outage=space(e,L"ていでんでいちにちじゅうでんきがつかえなかった");
    check(outage.text==L"停電で一日中電気が使えなかった" &&
          outage.clauses==Strings{L"ていでんで",L"いちにちじゅう",L"でんきが",L"つかえなかった"},
          "power outage preserves day count",{},outage.text);
    expect(e,L"えきまえにやっきょくがよんけんもある",L"駅前に薬局が四軒もある");
    expect(e,L"もじすうはにじゅうじまで",L"文字数は二十字まで");
    expect(e,L"ぎあをにそくにいれた",L"ギアを二速に入れた");
    expect(e,L"よんそくにしふとする",L"四速にシフトする");
    expect(e,L"にそくほこう",L"二足歩行");
    expect(e,L"すりっぱをにそくよういする",L"スリッパを二足用意する");
    expect(e,L"きろくがじゅうごけんならんでいる",L"記録が十五件並んでいる");
    expect(e,L"こんびにからじゅうごけんつうほうがあった",L"コンビニから十五件通報があった");
    expect(e,L"まずははじめてみる",L"まずは始めてみる");
    expect(e,L"このみせははじめてきた",L"この店は初めて来た");
    expect(e,L"せいふくをはじめてきた",L"制服を初めて着た");
    expect(e,L"しごとをはじめていっしゅうかん",L"仕事を始めて一週間");
    expect(e,L"かぶをかいましました",L"株を買い増しました");
    expect(e,L"ごびっとのせいすう",L"五ビットの整数");
    expect(e,L"へっだーはにばいと",L"ヘッダーは二バイト");
    expect(e,L"ひともじはごばいとです",L"一文字は五バイトです");
    expect(e,L"でーたりょうをにばいとする",L"データ量を二倍とする");
    expect(e,L"ほうかごにばいと",L"放課後にバイト");
    expect(e,L"にてください",L"煮てください");
    expect(e,L"よってください",L"寄ってください");
    expect(e,L"ふってください",L"振ってください");
    expect(e,L"あめがふってほしい",L"雨が降ってほしい");
    expect(e,L"ふえをふいてください",L"笛を吹いてください");
    expect(e,L"きてください、かぜをひきますよ",L"着てください、風邪をひきますよ");
    expect(e,L"おいてあります",L"置いてあります");
    expect(e,L"しめずにおいてください",L"閉めずにおいてください");
    expect(e,L"はこをかさねずにおいてください",L"箱を重ねずに置いてください");
    expect(e,L"かいぎにおいて",L"会議において");
    expect(e,L"えきにおいてきた",L"駅に置いてきた");
    expect(e,L"こんなのはじめてみた",L"こんなの初めて見た");
    expect(e,L"うんどうをはじめてみた",L"運動を始めてみた");
    expect(e,L"はじめてみよう",L"始めてみよう");
    expect(e,L"うんもうすぐつく",L"うんもうすぐ着く");
    expect(e,L"うんうんみたよ",L"うんうん見たよ");
    expect(e,L"うんもじつりょくのうち",L"運も実力のうち");
    expect(e,L"はいそうしました",L"配送しました");
    expect(e,L"そうそうにしつれいします",L"早々に失礼します");
    expect(e,L"じゃあまってる",L"じゃあ待ってる");
    expect(e,L"じゃあまっているならもらう",L"じゃ余っているならもらう");
    auto sight=space(e,L"はじめてみた");
    check(sight.text==L"初めて見た" && sight.has(0,L"始めてみた"),"alternative activity",{},sight.text);
    auto wipe=space(e,L"ふいてください");
    check(wipe.text==L"拭いてください" && (wipe.has(0,L"吹いて") || wipe.has(0,L"吹いてください")),
          "alternative verb in short command",{},wipe.text);
    auto stock=space(e,L"かぶをかいましたか");
    check(stock.text==L"株を買いましたか" && stock.has(1,L"買い増したか"),"stock alternative",{},stock.text);
    auto nose=space(e,L"はなをかみたい");
    check(nose.text==L"鼻をかみたい" && nose.has(1,L"噛みたい"),"bite alternative",{},nose.text);
    auto capacity=space(e,L"ふたりはいれる");
    check(capacity.text==L"二人入れる" && capacity.clauses==Strings{L"ふたり",L"はいれる"},
          "capacity segmentation",{},capacity.text);
}

static void preferences(DictionaryEngine& e) {
    const W r=L"れんらくない", target=L"連絡ない", other=L"連絡内";
    auto initial=space(e,r);
    check(initial.text==target && initial.has(0,other),"alternative retained",r,initial.text);
    e.AdjustCandidatePref(r,other,1);
    expect(e,r,other);
    e.AdjustCandidatePref(r,L"",0);
    e.AdjustCandidatePref(r,target,-1);
    check(space(e,r).text!=target,"demotion",r);
    e.AdjustCandidatePref(r,target,-2);
    auto hidden=space(e,r);
    check(hidden.text!=target && !hidden.has(0,target),"hidden item",r,hidden.text);
    e.AdjustCandidatePref(r,L"",0);
    expect(e,r,target);
    check(e.RecordLearning(r,other,L"",target),"explicit learning",r);
    expect(e,r,other);
    expect(e,r,target,false);
    e.AdjustCandidatePref(r,L"",0);
    expect(e,L"ぎゅうにゅうない",L"牛乳ない");
    e.AdjustCandidatePref(L"ない",L"内",1);
    expect(e,L"ぎゅうにゅうない",L"牛乳内");
    e.AdjustCandidatePref(L"ない",L"",0);
    const W frequency=L"しゅうにじゅうけん", amount=L"にじゅうけん", asParticle=L"に十件";
    check(!space(e,L"まいしゅうにじゅうけん").has(1,asParticle),"no extra particle after every week");
    const auto counts=space(e,frequency);
    check(counts.text==L"週二十件" && counts.has(1,asParticle),"alternate count preserves first choice",frequency,counts.text);
    e.AdjustCandidatePref(amount,asParticle,1);
    expect(e,frequency,L"週に十件");
    expect(e,amount,asParticle);
    expect(e,L"しゅう20けん",L"週20件");
    e.AdjustCandidatePref(amount,asParticle,-1);
    expect(e,frequency,L"週二十件");
    e.AdjustCandidatePref(amount,asParticle,-2);
    check(!space(e,frequency).has(1,asParticle),"hide alternate count");
    e.AdjustCandidatePref(amount,L"",0);
    check(e.RecordLearning(amount,asParticle,L"週",L"二十件"),"learn alternate count");
    expect(e,frequency,L"週に十件");
    e.AdjustCandidatePref(amount,L"",0);
    const W blackout=L"ていでんでいちにちじゅうでんきがつかえなかった";
    e.AdjustCandidatePref(L"じゅうでんきが",L"充電器が",1);
    const auto charger=space(e,blackout);
    check(charger.text==L"停電で一日充電器が使えなかった" &&
          charger.clauses==Strings{L"ていでんで",L"いちにち",L"じゅうでんきが",L"つかえなかった"},
          "respect pinned charger",blackout,charger.text);
    e.AdjustCandidatePref(L"じゅうでんきが",L"",0);
    expect(e,blackout,L"停電で一日中電気が使えなかった");
    const W site=L"まださいとにはいれない";
    expect(e,site,L"まだサイトに入れない");
    e.AdjustCandidatePref(L"さいとには",L"サイトには",1);
    auto original=space(e,site);
    check(original.clauses==Strings{L"まだ",L"さいとには",L"いれない"} && original.text==L"まだサイトには入れない",
          "respect pinned original boundary",site,original.text);
    e.AdjustCandidatePref(L"さいとには",L"",0);
    expect(e,site,L"まだサイトに入れない");
    e.AdjustCandidatePref(L"くらいね",L"くらいね",1);
    check(space(e,L"がめんくらいね").text!=L"画面暗いね","pinned part of learned pair");
    e.AdjustCandidatePref(L"くらいね",L"",0);
    // An explicitly selected candidate on a new part must not erase the
    // very boundary needed to display it again.
    const W count=L"ふたりはいれる";
    e.AdjustCandidatePref(L"ふたり",L"2人",1);
    expect(e,count,L"2人入れる");
    e.AdjustCandidatePref(L"ふたり",L"",0);
    e.AdjustCandidatePref(L"はいれる",L"は入れる",1);
    auto changed=space(e,count);
    check(changed.text==L"二人は入れる" && changed.clauses==Strings{L"ふたり",L"はいれる"},
          "pin on recut clause",count,changed.text);
    e.AdjustCandidatePref(L"はいれる",L"",0);
    e.AdjustCandidatePref(L"はいれる",L"入れる",-2);
    auto concealed=space(e,count);
    check(concealed.clauses==Strings{L"ふたり",L"はいれる"} && !concealed.has(1,L"入れる"),
          "hide on recut clause",count,concealed.text);
    e.AdjustCandidatePref(L"はいれる",L"",0);
    check(e.RecordLearning(L"はいれる",L"は入れる",L"二人",L"入れる"),"record on recut clause");
    expect(e,count,L"二人は入れる");
    expect(e,count,L"二人入れる",false);
    e.AdjustCandidatePref(L"はいれる",L"",0);
    // A context-only counter may not have been in the original candidate
    // list. Verify that pinning the inserted spelling keeps it available.
    const W truck=L"しゃけんでいちだいきゅうしゃになるので、らいしゅうははいしゃがきびしい";
    const W unit=L"いちだいきゅうしゃに", vehicle=L"一台休車に";
    const auto hasCounter=[&](bool visible) {
        const auto got=space(e,truck);
        const auto at=std::find(got.clauses.begin(),got.clauses.end(),unit);
        const auto i=size_t(at-got.clauses.begin());
        const bool exists=at!=got.clauses.end() && got.has(i,vehicle);
        const bool top=exists && got.choices[i].front()==vehicle;
        check(at!=got.clauses.end() && (visible ? top : !exists),"generated counter preference",unit,got.text);
    };
    hasCounter(true);
    e.AdjustCandidatePref(unit,vehicle,1);
    hasCounter(true);
    expect(e,unit,vehicle);
    // OP_CONVERT may arrive without the previous clause list after a pin.
    // Also cover a manually edited text with only the left context.
    for (const W context : {W(),W(L"車検で")}) {
        DictionaryEngine::SentenceState empty;
        e.PutSentence1210(empty);
        const auto rebuilt=e.ConvertClause(unit,unit,false,false,9,true,true,true,true,context,context,
                                           context.empty() ? W() : W(L"しゃけんで"));
        check(!rebuilt.empty() && rebuilt.front().text==vehicle,"pin without sentence snapshot",unit,
              rebuilt.empty() ? W() : rebuilt.front().text);
    }
    e.AdjustCandidatePref(unit,vehicle,-2);
    hasCounter(false);
    e.AdjustCandidatePref(unit,L"",0);
}

static bool openModel(DictionaryEngine& e,const W& dir) {
    if (previousRank) e.SetTuneByName(L"rank138",0);
    e.OpenMappedDictsFromPaths(dir+L"addy_dict.bin",dir+L"addy_en.bin",dir+L"addy_net.bin",
        dir+L"addy_extra.bin",dir+L"addy_lm.bin",dir+L"addy_stat.bin");
    return e.HasStatModel();
}
int wmain(int argc,wchar_t** argv) {
    previousRank=argc==3 && W(argv[2])==L"--rank137";
    if (argc!=2 && !previousRank) return 2;
    const W dir=W(argv[1])+L"\\";
    wchar_t mock[MAX_PATH]={};
    if (FAILED(AddyTest::Folder(nullptr,CSIDL_LOCAL_APPDATA,nullptr,0,mock))) return 3;
    const W profile=W(mock)+L"\\AddyIME";
    if (SettingsManager::GetDataDir()!=profile ||
        SettingsManager::GetUserDictPath()!=profile+L"\\user_dict.tsv" ||
        SettingsManager::GetLearningPath()!=profile+L"\\learning.tsv" ||
        SettingsManager::GetCandPrefsPath()!=profile+L"\\cand_prefs.tsv") return 3;
    shortPairs(dir);
    contexts();
    units();
    {
        DictionaryEngine e;
        if (!openModel(e,dir)) return 4;
        conversion(e);
        preferences(e);
    }
    {
        const auto data=utf8(L"れんらくない\t連絡ナイ\t名詞\nぎゅうにゅう\t牛入\t名詞\n");
        HANDLE h=CreateFileW(SettingsManager::GetUserDictPath().c_str(),GENERIC_WRITE,0,nullptr,
                             CREATE_NEW,FILE_ATTRIBUTE_NORMAL,nullptr);
        if (h==INVALID_HANDLE_VALUE) return 5;
        DWORD wrote=0;
        const bool ok=WriteFile(h,data.data(),DWORD(data.size()),&wrote,nullptr)!=0;
        CloseHandle(h);
        if (!ok || wrote!=data.size()) return 5;
        DictionaryEngine e;
        if (!openModel(e,dir)) return 4;
        expect(e,L"れんらくない",L"連絡ナイ");
        auto partial=space(e,L"ぎゅうにゅうない");
        check(partial.text.find(L"牛入")==0,"registered partial reading",{},partial.text);
    }
    for (const auto* f:{L"\\user_dict.tsv",L"\\learning.tsv",L"\\cand_prefs.tsv"})
        DeleteFileW((profile+f).c_str());
    std::printf("rank=%s checked=%d failures=%d\n",previousRank ? "137" : "default",checked,failures);
    return failures ? 1 : 0;
}
