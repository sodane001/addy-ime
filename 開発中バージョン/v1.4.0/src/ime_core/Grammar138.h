#pragma once
#include <algorithm>
#include <string>
#include <string_view>
#include "Grammar138Counter.h"
#include "Grammar138Roles.h"

// Local grammatical contrasts. Return only the replacement for the current
// clause. The caller verifies it against the candidate list or the exact
// reading and a dictionary path. The other clauses remain editable.
struct AddyGrammar138 : AddyGrammar138Roles {
    static bool End(V s) {
        return s.empty() || V(L"。！？!?…」』").find(s.front()) != V::npos;
    }
    static V SincePause(V s) {
        const auto pos = s.find_last_of(L"、。！？!?…「」");
        return pos == V::npos ? s : s.substr(pos+1);
    }
    static bool Relevant(V r, V top, int mode) {
        return ((mode & 1) && top.find(L'内') != V::npos && r.find(L"ない") != V::npos) ||
               ((mode & 2) && top.find(L"行け") != V::npos && r.find(L"いけ") != V::npos) ||
               ((mode & 4) && r.find(L'よ') != V::npos && top.find_first_of(L"よ寄依酔") != V::npos) ||
               ((mode & 8) && Begins(r,{L"たっ",L"たつ",L"たち",L"たた",L"たて"})) ||
               ((mode & 16) && (EndsAny(r,{L"しな",L"しさ"}) ||
                    Starts(r,L"いえで"))) ||
               ((mode & 64) && Begins(r,{L"あった",L"あって",L"もうけ",L"はし"})) ||
               ((mode & 256) && (Begins(r,{L"はじめて",L"おまかせ"}) || r.find(L"おいて")!=V::npos ||
                    (Starts(r,L"み") && Begins(top,{L"見",L"み"})))) ||
               ((mode & 512) && r.size()<=20 && r.find_first_of(L"てで")!=V::npos) ||
               ((mode & 1024) && r.size()<=4 && Is(r,{L"うん",L"うんうん",L"そうそう",L"はい",L"あっ"}));
    }

    // A noun verified in the training data can be followed by conversational
    // ない with an omitted が. Do not search for an arbitrary suffix: 駅内
    // and 期限内, for example, must not be reinterpreted to fit a noun.
    static bool Missing(V before) {
        static constexpr V words[] = {
#include "Grammar138Nouns.inc"
        };
        V noun = SincePause(before);
        if (noun.empty()) return false;
        for (int pass = 0; pass < 3; ++pass) {
            if (std::binary_search(std::begin(words), std::end(words), noun)) return true;
            auto size = noun.size();
            for (V p : {L"今のところ",L"もしかして",L"やっぱり",L"もうすぐ",L"あんまり",L"全然",L"全く",L"最近",
                        L"本当に",L"明日",L"今日",L"今夜",L"今朝",L"今週",L"来週",L"今月",L"来月",L"今度",L"今",
                        L"まだ",L"もう",L"あれ",L"それ",L"ここ",L"そこ",L"どこか",L"ちょっと"}) {
                if (!Starts(noun,p)) continue;
                noun.remove_prefix(p.size());
                if (Begins(noun,{L"は",L"も",L"に"})) noun.remove_prefix(1);
                break;
            }
            if (size == noun.size() || noun.empty()) break;
        }
        return false;
    }

    static bool NeedsTo(V before) {
        const auto s = SincePause(before);
        if (EndsAny(s,{L"なきゃ",L"なくちゃ",L"なければ",L"なくては",L"ないと",L"なきゃあ",L"ねば"})) {
            // A conditional can describe actual access, e.g. 車がないと行けない.
            // Retain it when the preceding predicate is about getting there.
            return !EndsAny(s,{L"がないと",L"もないと",L"はないと",L"でないと",L"じゃないと",
                L"いないと",L"乗らないと",L"乗り換えないと",L"歩かないと",L"通らないと",L"渡らないと",
                L"越えないと",L"回らないと",L"使わないと",L"ならないと",L"許可がなければ",
                L"がなければ",L"でなければ",L"じゃなければ",L"がなきゃ",L"がなくちゃ",L"でなくちゃ",L"がなくては"}) &&
                !Has(s,{L"までの道",L"交通手段",L"経由",L"まで行くには",L"そこへ",L"そこには",L"現地へ"});
        }
        // Prohibitive 〜んじゃ / 〜いじゃ comes from a verb in で.
        // A noun followed by じゃ can describe genuine inability to go.
        return EndsAny(s,{L"ては",L"んでは",L"ちゃ",L"ちゃあ",L"んじゃ",L"いじゃ"}) &&
               !EndsAny(s,{L"もんじゃ",L"ひとりじゃ",L"一人じゃ",L"二人じゃ",L"ふたりじゃ",
                           L"さんじゃ",L"くんじゃ",L"ちゃんじゃ",L"自分じゃ",L"自分だけじゃ",L"この時間じゃ"});
    }

    // Distinguish location に + 寄る from によって (by/depending on).
    // Test the text adjoining に even when the noun and verb ended up as
    // one clause, e.g. 駅によって vs. 駅に | よって.
    static wchar_t Yoru(V before, wchar_t old, V tail) {
        if (!Ends(before,L"に")) return 0;
        const V noun = SincePause(before.substr(0,before.size()-1));
        if (noun.empty()) return 0;
        const bool location = EndsAny(noun,{L"学校",L"会社",L"職場",L"事務所",L"実家",L"自宅",L"駅",
            L"お店",L"店",L"屋",L"売店",L"薬局",L"病院",L"銀行",L"郵便局",L"スーパー",L"コンビニ",
            L"カフェ",L"デパート",L"ホームセンター",L"レジ",L"交番",L"窓口",L"受付",L"図書館",
            L"ロッカー",L"トイレ",L"サービスエリア",L"道の駅",L"駐車場",L"ガソリンスタンド",L"公園",
            L"ATM",L"ショッピングモール",L"温泉",L"ホテル",L"友達の家",L"友人の家",L"うち"});
        const bool position = EndsAny(noun,{L"前",L"後ろ",L"近く",L"左",L"右",L"右側",L"左側",L"奥",L"端",
            L"手前",L"真ん中",L"中央",L"あっち",L"こっち",L"そっち",L"脇",L"こちら",L"向こう側"});
        const bool direction = Has(noun,{L"もう少し",L"ちょっと",L"少し",L"いったん",L"もっと",L"あと一歩",L"もう一歩"});
        const bool compare = Begins(tail,{L"って違",L"って異な",L"って決ま",L"って変わ",L"ってかなり違",
            L"って大きく変",L"って大きく異",L"ってまちまち",L"って多少",L"って多少の",L"ってばらつ",
            L"っては違",L"っては異",L"っては変",L"って、違",L"って、異",L"って、変"});
        const bool source = EndsAny(noun,{L"調査",L"発表",L"資料",L"情報",L"関係者",L"報道",L"話",L"説明",L"予報",L"統計",L"証言",L"記事"});
        const bool depends = Starts(tail,L"っては") && !Begins(tail,{L"ってはいけ",L"っては行け",L"ってはだめ",L"ってはダメ",
            L"ってはなら",L"っては帰",L"っては買",L"っては、また",L"ってはな",L"ってはら",L"ってはし"});
        if ((old == L'寄' || old == L'依') && (compare || depends ||
            (source && Begins(tail,{L"れば",L"ると",L"りますと"})))) return L'よ';
        if (compare || Begins(tail,{L"っては",L"るもの",L"らず",L"る違",L"らなければ",L"る影響",L"ると、"}))
            return 0;
        if (old == L'寄' || old == L'酔') return 0;
        if (position && (direction || (tail!=L"って" && EndsAny(noun,{L"近く",L"右",L"左",L"後ろ",L"手前",L"あっち",L"こっち",L"そっち"}))) &&
            Begins(tail,{L"って",L"った",L"ると",L"りま",L"るよ",L"ろう",L"ってく",L"って下"})) return L'寄';
        if (!location) return 0;
        if (Begins(tail,{L"ってから",L"って行",L"っていく",L"って帰",L"って買",L"ってき",L"って来",L"ってもら",
             L"ってくれ",L"ってくださ",L"って下さ",L"ってほし",L"って欲し",L"っておい",L"っておこ",L"っておく",
             L"ってみる",L"ってみよ",L"ってみた",L"ってもいい",L"りたい",L"りました",L"ります",L"れる",
             L"れそう",L"ろう",L"らない",L"ろっ",L"った"}) ||
            (Starts(tail,L"って") && Has(tail.substr(2,18),{L"を買",L"買い物",L"を受け取",L"を借り",L"を返し",L"を渡し",L"を取って"})))
            return L'寄';
        if (Begins(tail,{L"る",L"って"}) && !Begins(tail,{L"ると",L"るに",L"るの",L"って異",L"って変"}) &&
            Has(noun,{L"ついで",L"帰り",L"ちょっと",L"これから",L"帰る前に",L"途中で",L"近所の",L"寄り道"})) return L'寄';
        return 0;
    }

    static bool Elapsed(V before) {
        auto s = before;
        for (V p : {L"以上",L"近く",L"ばかり",L"ほど",L"ぐらい",L"くらい",L"程度",L"あまり",L"が",L"も"}) {
            if (Ends(s,p)) { s.remove_suffix(p.size()); break; }
        }
        if (Ends(s,L"半")) s.remove_suffix(1);
        for (V unit : {L"時間",L"日間",L"週間",L"か月",L"カ月",L"ヶ月",L"年間",L"秒間",L"分間",
                       L"秒",L"分",L"日",L"週",L"年",L"月",L"晩"}) {
            if (!Ends(s,unit) || s.size()==unit.size()) continue;
            const auto c = s[s.size()-unit.size()-1];
            return V(L"一二三四五六七八九十百千万何半数０１２３４５６７８９0123456789").find(c)!=V::npos;
        }
        return EndsAny(s,{L"しばらく",L"ずいぶん時間",L"かなり時間",L"長い年月",L"月日",L"時間が"});
    }

#include "Grammar138Dialogue.inc"
#include "Grammar138Replies.inc"

    static std::wstring Better(V r, V t, V left, V right, int mode) {
        if (t.empty() || r.size()<2) return {};
        const auto replace = [t](size_t start,size_t n,V target) {
            return std::wstring(t).replace(start,n,target);
        };
        if ((mode & 1024) && r.size()<=4 && left.empty() && !right.empty()) {
            auto word=Reply138(r,t,left,right);
            if (!word.empty()) return word;
        }
        if (mode & 256) {
            auto word=Dialogue138(r,t,left,right);
            if (!word.empty()) return word;
        }
        if (mode & 512) {
            auto word=Request138(r,t,left,right);
            if (!word.empty()) return word;
        }
        if (mode & 64) {
            if (const wchar_t x=Atta(r,t,left,right)) return replace(0,1,V(&x,1));
            if (Starts(r,L"はし")) return Edge(r,t,left,right);
            if (Starts(r,L"もうけ") && Starts(t,L"設け") && r.substr(3)==t.substr(2) &&
                EndsAny(left,{L"投資で",L"商売で",L"株で",L"売買で",L"取引で",L"転売で",L"副業で",L"ギャンブルで"}))
                return replace(0,1,L"儲");
        }
        if ((mode & 1) && t.find(L'内') != V::npos) {
            const auto p = t.rfind(L'内');
            const auto tail = t.substr(p+1);
            if (Ends(r,tail) && r.size()>=tail.size()+2 && r.substr(r.size()-tail.size()-2,2)==L"ない") {
                const auto after = std::wstring(tail)+std::wstring(right.substr(0,12));
                const V end = V(after).substr(0,after.find_first_of(L"。！？!?…」』"));
                if (Is(end,{L"",L"の",L"よ",L"ね",L"のかな",L"のかも",L"かも",L"かな",L"よね",L"のか",
                           L"んだ",L"んです",L"んだよ",L"んだけど",L"みたい",L"ですか"}) &&
                    Missing(std::wstring(Last(left,24))+std::wstring(t.substr(0,p))))
                    return replace(p,1,L"ない");
            }
        }
        if ((mode & 2) && t.find(L"行け") != V::npos) {
            const auto p = t.rfind(L"行け");
            const V rest = t.substr(p+2);
            if (Begins(rest,{L"ない",L"なかっ",L"なく",L"なけれ",L"ません"}) && Ends(r,rest) &&
                r.size()>=rest.size()+2 && r.substr(r.size()-rest.size()-2,2)==L"いけ" &&
                NeedsTo(std::wstring(Last(left,24))+std::wstring(t.substr(0,p)))) return replace(p,1,L"い");
        }
        if ((mode & 4) && r.find(L'よ') != V::npos) {
            for (size_t p=0;p+1<t.size();++p) {
                if (V(L"よ寄依酔").find(t[p])==V::npos || V(L"っるれりらろ").find(t[p+1])==V::npos) continue;
                if ((p ? t[p-1] : left.empty() ? wchar_t(0) : left.back()) != L'に') continue;
                const auto before = std::wstring(Last(left,32))+std::wstring(t.substr(0,p));
                const auto tail = std::wstring(t.substr(p+1))+std::wstring(right.substr(0,24));
                const auto word = Yoru(before,t[p],tail);
                if (word && word!=t[p]) return replace(p,1,V(&word,1));
            }
        }
        if ((mode & 8) && t.size()>=2 && V(L"立経建た").find(t[0])!=V::npos &&
            Begins(r,{L"たった",L"たって",L"たつ",L"たちま",L"たたさ",L"たてば"}) &&
            t.substr(1)==r.substr(1) && Elapsed(left)) {
            const auto after = std::wstring(t.substr(1))+std::wstring(right.substr(0,16));
            const bool standing = Begins(after,{L"って待",L"ってくださ",L"って下さ",L"ってもら",L"っていてくださ",
                      L"ったまま",L"って並",L"ってほし",L"って欲し",L"たされ",L"ち続け",L"ちっぱなし"}) ||
                Has(Last(left,18),{L"教壇に",L"ここに",L"列に",L"足で",L"自分で",L"座らず",L"壁の前に",L"立ったまま",L"静かに"});
            if (standing && (t[0]==L'経' || t[0]==L'た')) return replace(0,1,L"立");
            const bool relative=Has(Last(left,16),{L"から",L"以来",L"後に",L"時間が",L"月日",L"いつの間に",L"気づけば"});
            if (!standing && (t[0]==L'立' || t[0]==L'建') &&
                !Begins(after,{L"ってから",L"っておく",L"ってみ",L"ってきた",L"っただけ",L"った状態"}) &&
                (relative || !Begins(after,{L"ってい",L"ってた",L"ってる",L"っており",L"っておら",L"ってな",L"ってろ"})))
                return replace(0,1,L"経");
        }
        if (mode & 16) {
            // Sentence-final し + な / さ. Product descriptions and academic
            // uses of 品 / 示唆 are compatible with the same sound.
            if (End(right)) {
                for (V old : {L"示唆",L"視差",L"品"}) {
                    if (!Ends(t,old)) continue;
                    const V tail = old==L"品" ? V(L"しな") : V(L"しさ");
                    if (!Ends(r,tail)) continue;
                    const auto before = std::wstring(Last(left,24))+std::wstring(t.substr(0,t.size()-old.size()));
                    const V slot = SincePause(before);
                    if (slot.empty() || !EndsAny(slot,{L"い",L"かった",L"だ",L"だった",L"ない",L"です",L"ます"})) continue;
                    if (Has(slot,{L"商品",L"買う",L"お店",L"値段",L"品質",L"研究",L"結果",L"分析",L"調査",L"知見",L"論文",L"議論",L"貴重",L"興味深"})) continue;
                    if (old==L"品" && !Has(slot,{L"ちょっと",L"けっこう",L"やっぱり",L"もう",L"さすがに",L"まだ",L"しんど"}) &&
                        !EndsAny(slot,{L"かった",L"寒い",L"暑い",L"熱い",L"眠い",L"痛い",L"忙しい",L"危ない",L"辛い",L"つらい",
                          L"悔しい",L"悲しい",L"寂しい",L"うれしい",L"嬉しい",L"怖い",L"恥ずかしい",L"遠い",L"遅い",L"早い",
                          L"難しい",L"だ",L"だった",L"です",L"ます"})) continue;
                    return replace(t.size()-old.size(),old.size(),tail);
                }
            }
            if (Starts(r,L"いえで") && Starts(t,L"家出") &&
                (Starts(t.substr(2),L"し") || (t.size()==2 && Begins(right,{L"し",L"する"})))) {
                V l = left;
                if (Ends(l,L"、")) l.remove_suffix(1);
                if (EndsAny(l,{L"は",L"を",L"も"})) {
                    l.remove_suffix(1);
                    if (EndsAny(l,{L"仕事",L"勉強",L"作業",L"宿題",L"練習",L"食事",L"洗濯",L"散髪",L"運動",L"手入れ",L"会議",L"料理",L"準備",L"テレワーク"}))
                        return replace(1,1,L"で");
                }
            }
        }
        return {};
    }
};
