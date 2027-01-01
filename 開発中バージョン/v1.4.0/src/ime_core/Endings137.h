#pragma once
#include <algorithm>
#include <initializer_list>
#include <string>
#include <string_view>

// v1.3.7. Resolve ambiguous endings using the local syntactic frame.
// These rules return a proposed spelling, never a new reading. The engine
// still verifies it against actual candidates or a constrained dictionary path.
namespace AddyEndings137 {
using View=std::wstring_view;
using List=std::initializer_list<View>;
inline bool Starts(View s,View part) {return s.substr(0,part.size())==part;}
inline bool Ends(View s,View part) {return s.size()>=part.size() && s.substr(s.size()-part.size())==part;}
inline bool Begins(View s,List words) {
    for (auto w:words) if (Starts(s,w)) return true;
    return false;
}
inline bool Follows(View s,List words) {
    for (auto w:words) if (Ends(s,w)) return true;
    return false;
}
inline bool Has(View s,List words) {
    for (auto w:words) if (s.find(w)!=View::npos) return true;
    return false;
}
inline bool Stop(View s) {
    return s.empty() || View(L"？?、。！!」…").find(s.front())!=View::npos;
}
inline bool Relevant(View r) {
    return Has(r,{L"は",L"どうし",L"でき",L"きた",L"きま",L"きて",L"いえで",L"うちに",
                  L"いっぱい",L"いちばん",L"たいへんか",L"いう",L"いらな",L"かいま",L"わかれ"});
}

inline bool Preference(View word) {
    return Follows(word,{L"犬",L"猫",L"ご飯",L"ごはん",L"パン",L"米",L"うどん",L"そば",L"ラーメン",
        L"コーヒー",L"紅茶",L"珈琲",L"お茶",L"ビール",L"ワイン",L"塩",L"醤油",L"味噌",
        L"字幕",L"吹き替え",L"吹替",L"紙",L"電子",L"現金",L"カード",L"朝",L"夜",L"山",L"海",
        L"夏",L"冬",L"シャワー",L"お風呂",L"インドア",L"アウトドア",L"洋食",L"和食"});
}
inline bool Comparison(View before) {
    return Has(before,{L"どっちか",L"どちらか",L"どちらと",L"どっちと",L"どっちも",
        L"断然",L"完全に",L"絶対に",L"どちらが",L"どっちが",L"どっち派",L"どちら派",L"というと",L"っていうと",
        L"と言うと",L"といえば",L"と言えば",L"派と",L"派か",L"派で"});
}


// A pair of alternatives can otherwise be split across か, e.g. into the
// surname 金子. Require two parallel nouns from the same category.
struct Option { View reading,word; int kind; };
inline constexpr Option Options[]={
    {L"ねこ",L"猫",1},{L"いぬ",L"犬",1},
    {L"ぱん",L"パン",2},{L"ごはん",L"ご飯",2},{L"こめ",L"米",2},
    {L"じまく",L"字幕",3},{L"ふきかえ",L"吹き替え",3},
    {L"こうちゃ",L"紅茶",4},{L"こーひー",L"コーヒー",4},{L"おちゃ",L"お茶",4},
    {L"そば",L"そば",5},{L"うどん",L"うどん",5},{L"らーめん",L"ラーメン",5},
    {L"うみ",L"海",6},{L"やま",L"山",6},
    {L"あさ",L"朝",7},{L"よる",L"夜",7},
    {L"わしょく",L"和食",8},{L"ようしょく",L"洋食",8},
    {L"げんきん",L"現金",9},{L"かーど",L"カード",9},
    {L"なつ",L"夏",10},{L"ふゆ",L"冬",10},
    {L"いんどあ",L"インドア",11},{L"あうとどあ",L"アウトドア",11}
};
inline const Option* Vote(View r) {
    if (!Ends(r,L"はか")) return nullptr;
    for (const auto& o:Options) if (r.substr(0,r.size()-2)==o.reading) return &o;
    return nullptr;
}

inline std::wstring Better(const std::wstring& reading,const std::wstring& a,
                           const std::wstring& left,const std::wstring& right) {
    const View r=reading, t=a, l=left, h=right;
    const auto replace=[&](size_t pos,size_t n,View to) {
        std::wstring out=a;
        out.replace(pos,n,to);
        return out;
    };
    // は after a choice can be a topic marker or the suffix 派. A
    // comparison/question or a noun predicate is required for the latter.
    if (Ends(r,L"は") && Ends(t,L"は")) {
        const auto stem=t.substr(0,t.size()-1);
        const auto next=Begins(h,{L"です",L"だよ",L"だね",L"だっ",L"なんです",L"なの",L"じゃない"});
        if ((Follows(stem,{L"どっち",L"どちら"}) && (Stop(h) || next)) ||
            (Preference(stem) && (next || (Stop(h) && Comparison(l)))))
            return replace(t.size()-1,1,L"派");
    }
    if (Starts(r,L"わかれ") && Starts(t,L"別れ") && Has(l,{L"派か",L"派と",L"意見が",L"賛否が"}))
        return replace(0,1,L"分か");

    // 同士 joins people or groups. Do not consume どうしよう, どうした,
    // or the grammatical term 動詞.
    const auto peer=r.find(L"どうし");
    if (peer!=r.npos && !Has(l,{L"文法",L"国語",L"日本語",L"英語",L"助動詞",L"名詞と"})) {
        const auto rest=r.substr(peer+3);
        const View after=rest.empty()?h:rest;
        if (Stop(after) || Begins(after,{L"の",L"で",L"と",L"だ",L"が",L"は",L"に",L"を",L"も"})) {
            for (View old:{L"どうし",L"同志",L"動詞"}) {
                const size_t pos=t.find(old);
                if (pos==t.npos) continue;
                const auto prior=pos?t.substr(0,pos):l;
                if (Follows(prior,{L"住民",L"学生",L"生徒",L"選手",L"大人",L"親",L"子供",L"子ども",
                    L"会社",L"企業",L"チーム",L"夫婦",L"近所",L"友達",L"友人",L"同僚",L"当事者",
                    L"本人",L"会員",L"社員",L"家族",L"仲間",L"隣",L"人間",L"動物",L"客",L"世代",
                    L"先生",L"参加者",L"利用者",L"親戚",L"保護者",L"学校",L"部署",L"国"}) &&
                    !Begins(after,{L"の活用",L"の使い",L"の意味",L"の変化",L"の原形",L"の一覧",L"の形"}))
                    return replace(pos,old.size(),L"同士");
            }
        }
    }
    // Means of travel and clothing followed by で + a form of 来る.
    // Keep destinations beginning in きた (北口 etc.) and true ability forms.
    const auto arrival=r.find(L"き");
    if (arrival!=r.npos && !Has(l,{L"やっと",L"ようやく",L"完成",L"作っ",L"組み立て",L"模型",L"工作",L"折り紙"})) {
        for (View old:{L"でき",L"出来",L"で着",L"着",L"き"}) {
            const auto at=t.rfind(old);
            if (at==t.npos) continue;
            const bool withDe=old.size()>1;
            if (!withDe && at!=0) continue;
            View prior=at?t.substr(0,at):l;
            if (!withDe) {
                if (!Ends(prior,L"で")) continue;
                prior.remove_suffix(1);
            }
            if (!Follows(prior,{L"車",L"電車",L"自転車",L"バス",L"タクシー",L"バイク",L"新幹線",L"飛行機",
                L"地下鉄",L"最終便",L"始発",L"終電",L"徒歩",L"船",L"フェリー",L"スーツ",L"半袖",L"長袖",
                L"サンダル",L"ヒール",L"スニーカー",L"私服",L"制服",L"格好",L"服装",L"薄着",L"軽装",L"裸足"})) continue;
            const View tail=t.substr(at+old.size());
            if (!Begins(tail,{L"た",L"て",L"まし",L"ます",L"ません"})) continue;
            if (Begins(tail,{L"たび",L"たて",L"た物",L"たもの",L"たばかり",L"ていない",L"ています",L"てる"})) continue;
            if (Begins(tail,{L"た"}) && Begins(h,{L"口",L"千住",L"区",L"海道",L"方向",L"側",L"に向か",L"へ向か"})) continue;
            if (withDe && r.find(L"でき")==r.npos) continue;
            if (!withDe && !Starts(r,L"き")) continue;
            return replace(at,old.size(),withDe?L"で来":L"来");
        }
    }

    // Preserve 家出 as a noun in a report of running away, and 家 + で
    // after a recurring activity. うち in a visit is a house, not 打つ.
    if (Starts(r,L"いえで") && Starts(t,L"家出し") &&
        Follows(l,{L"いつも",L"普段は",L"ふだんは",L"作業は",L"仕事は",L"勉強は",L"手入れは"}) &&
        !Has(l,{L"喧嘩",L"けんか",L"捜索",L"行方",L"息子",L"娘",L"子供",L"子ども"}))
        return replace(1,1,L"で");
    if (Starts(r,L"いえでした") && Starts(t,L"家でした") &&
        Follows(l,{L"喧嘩して",L"けんかして",L"叱られて",L"反発して",L"怒られて",L"置き手紙を残して"}))
        return replace(1,1,L"出");
    if (Starts(r,L"うちに") && Starts(t,L"打ちに") &&
        Follows(l,{L"が",L"は",L"も",L"に",L"から",L"が、"}) &&
        !Has(l,{L"球",L"ボール",L"テニス",L"バット",L"バッティング",L"練習場",L"ゴルフ",L"野球",L"釘",L"ワクチン",L"注射",L"太鼓",L"蕎麦",L"そば"}) &&
        (Begins(t.substr(3),{L"来",L"くる",L"きた",L"きま"}) || (t.size()==3 && Begins(h,{L"来",L"くる",L"きた",L"きま"}))))
        return replace(0,1,L"う");

    // A unit with a price, portion, limit or order. Leave the adverb of
    // quantity alone in expressions such as 水をいっぱい飲む.
    const auto full=t.find(L"いっぱい");
    if (full!=t.npos && r.find(L"いっぱい")!=r.npos) {
        const auto prior=full?t.substr(0,full):l;
        const View tail=t.substr(full+4);
        const auto after=tail.empty()?h:tail;
        const bool order=Begins(after,{L"ください",L"下さい",L"お願い",L"頼",L"だけ",L"分",L"ずつ",L"いくら",L"当たり"});
        if ((Follows(prior,{L"もう",L"あと"}) && order) ||
            (Follows(prior,{L"コーヒー",L"珈琲",L"紅茶",L"お茶",L"緑茶",L"牛乳",L"水",L"ビール",L"酒",L"ワイン",
                 L"ラーメン",L"うどん",L"そば",L"スープ",L"味噌汁",L"ジュース"}) &&
             (order || (Starts(after,L"で") && (Has(h.substr(0,9),{L"円",L"十分",L"充分",L"足り",L"足る",L"いい"}) ||
                                                   Has(after,{L"円",L"十分",L"充分"}))))))
            return replace(full,4,L"一杯");
    }
    if (Starts(r,L"いちばん") && Starts(t,L"いちばん") &&
        Begins(t.size()>4?t.substr(4):h,{L"上",L"下",L"右",L"左",L"奥",L"手前",L"前",L"後ろ",L"端"}))
        return replace(0,4,L"一番");
    if (Starts(r,L"かいまし") && Starts(t,L"買いまし") &&
        (Begins(t.substr(4),{L"する",L"し",L"を",L"の",L"に",L"も"}) ||
         (t.size()==4 && (Stop(h) || Begins(h,{L"する",L"した",L"を",L"の",L"検討"})))) &&
        Has(l,{L"株",L"銘柄",L"投資",L"保有",L"追加",L"証券",L"売却",L"相場",L"下落",L"値下がり"}))
        return replace(2,1,L"増");
    if (Starts(r,L"かいました") && Starts(t,L"買い増した") &&
        (Starts(t.substr(5),L"か") || (t.size()==5 && Starts(h,L"か"))) &&
        !Has(l,{L"追加",L"さらに",L"更に",L"下落",L"買い増"}))
        return replace(2,1,L"ま");

    if (Starts(r,L"たいへんか") && Starts(t,L"大変化") &&
        (Follows(l,{L"どれだけ",L"どのくらい",L"どれほど",L"どんなに",L"いかに",L"どんな",L"どの程度"}) ||
         Begins(t.substr(3),{L"も知れ",L"もしれ",L"な",L"と思"})))
        return replace(2,1,L"か");
    if (r.find(L"いう")!=r.npos) {
        const auto say=t.find(L"言う");
        if (say!=t.npos) {
            const auto prior=say?t.substr(0,say):l;
            const View rest=say+2<t.size()?t.substr(say+2):h;
            if ((Follows(prior,{L"と",L"って"}) && Begins(rest,{L"こと",L"事",L"噂",L"話",L"知らせ",L"理由",L"意味",L"点",L"方法",L"考え",L"場所",L"名前"})) ||
                (Follows(prior,{L"ないと",L"だと",L"あると"}) && Begins(rest,{L"人は",L"人が",L"人も"})) ||
                (Follows(prior,{L"と",L"って"}) && Begins(rest,{L"と",L"なら"}) && Has(l,{L"どっちか",L"どちらか",L"どちらと",L"どっちと"})))
                return replace(say,1,L"い");
        }
    }
    if (Starts(r,L"いらな") && Begins(t,{L"入らな",L"要らな"}) &&
        (!Follows(l,{L"に",L"には",L"に、",L"にもう",L"にも",L"へ"}) || Ends(l,L"それまでに")) &&
        (Follows(l,{L"もう",L"まだ",L"それまでに",L"不用品や",L"使わない"}) ||
         Begins(h,{L"服を",L"家具を",L"荷物を",L"本を",L"荷物は"})) &&
        !Has(l,{L"箱",L"袋",L"棚",L"車",L"かばん",L"鞄",L"財布",L"部屋",L"容器",L"サイズ",L"スペース"}))
        return replace(0,1,L"い");
    return {};
}
} // namespace AddyEndings137
