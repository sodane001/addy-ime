// The corpus prefers 初めて見た in isolation, but a new activity or
    // a proposed starting point can turn みる into an auxiliary.
    static bool Starting(V before) {
        return EndsAny(before,{L"まずは",L"手始めに",L"試しに",L"少しずつ",L"今から",L"今日から",L"明日から",
            L"仕事を",L"勉強を",L"運動を",L"練習を",L"習い事を",L"趣味を",L"散歩を",L"栽培を",L"事業を",
            L"商売を",L"投資を",L"ゲームを",L"英会話を",L"ダイエットを",L"レッスンを",L"トレーニングを"});
    }
    static bool FirstSight(V before) {
        if (before.empty()) return true;
        if (EndsAny(before,{L"こんなの",L"こんなもの",L"生まれて",L"生まれてから",L"人生で",L"実際に",
            L"直接",L"じかに",L"直に",L"この目で",L"テレビで",L"ニュースで",L"映像で",L"写真で",
            L"目の前で",L"動物園で",L"水族館で",L"美術館で",L"博物館で"})) return true;
        if (Ends(before,L"を")) before.remove_suffix(1);
        else if (!Has(before,{L"こんな",L"あんな",L"そんな"})) return false;
        return EndsAny(before,{L"の",L"これ",L"それ",L"こんなもの",L"こんな物",L"本物",L"実物",L"人",L"顔",
            L"解説",L"説明",L"広告",L"文字",L"建物",L"模型",L"標本",L"動き",L"猫",L"犬",L"苗",L"色",L"模様",
            L"表情",L"姿",L"様子",L"光景",L"場面",L"瞬間",L"現象",L"景色",L"風景",L"夜景",L"絶景",
            L"写真",L"映像",L"画像",L"動画",L"絵",L"絵画",L"作品",L"展示",L"舞台",L"芸",L"地図",
            L"車",L"電車",L"飛行機",L"動物",L"鳥",L"魚",L"虫",L"花",L"桜",L"海",L"山",L"雪",L"虹",L"星",L"空"});
    }
    // A duration used as the complement of 始めて. Do not trigger on a
    // quantity followed by an object marker, e.g. 初めて三時間を切った.
    static bool SinceStart(V after) {
        if (Starts(after,L"もう")) after.remove_prefix(2);
        if (Starts(after,L"半年")) after.remove_prefix(2);
        else {
            const auto size=after.find_first_not_of(L"一二三四五六七八九十数");
            if (!size || size==V::npos || size>4) return false;
            after.remove_prefix(size);
            const auto n=after.size();
            for (V unit : {L"週間",L"か月",L"カ月",L"ヶ月",L"年",L"週",L"日"}) {
                if (Starts(after,unit)) { after.remove_prefix(unit.size()); break; }
            }
            if (after.size()==n) return false;
        }
        return End(after) || after==L"目" || Begins(after,{L"目です",L"目に",L"目だ",L"目で",L"になる",L"になります",L"になった",
                                            L"たった",L"たちま",L"経っ",L"経ち"});
    }
    static std::wstring FirstTime138(V r,V t,V left,V right) {
        const V before=SincePause(left);
        if (Starts(r,L"はじめて") && Begins(t,{L"初めて",L"始めて"})) {
            const auto suffix=std::wstring(t.substr(3))+std::wstring(right.substr(0,12));
            const bool verb=Begins(suffix,{L"おいた",L"おいて",L"おきます",L"いただけますか",L"いただけませんか",
                                           L"もらえますか",L"もらえませんか",L"いてください",L"いて下さい",
                                           L"ほしい人",L"ほしいん",L"ほしいと",L"ほしいな"}) ||
                            Is(suffix,{L"ほしい",L"よかった",L"よかったね"}) ||
                            (r==L"はじめて" && (left.empty() || Starting(before)) && SinceStart(suffix));
            if (verb && t.front()==L'初') return L"始めて"+std::wstring(t.substr(3));
            // Arrival or trying on clothing, as opposed to an activity
            // that has been starting gradually (咲き始めてきた).
            if (r.size()>=6 && Begins(r,{L"はじめてきた",L"はじめてきました"}) && t.size()>=5 &&
                V(L"来着き").find(t[3])!=V::npos && t.substr(4)==r.substr(5) &&
                !Begins(r,{L"はじめてきたい",L"はじめてきたく",L"はじめてきたな"})) {
                const bool topic=EndsAny(before,{L"を",L"は",L"も"});
                const bool clothing=topic && EndsAny(before.substr(0,before.size()-1),
                    {L"服",L"着物",L"浴衣",L"スーツ",L"シャツ",L"コート",L"ワンピース",L"ドレス",L"和装",L"着ぐるみ"});
                const bool visitor=left.empty() && Begins(suffix,{L"きた人",L"きた親",L"きた客",L"きた方",L"きた場所",L"きた街"});
                const bool place=EndsAny(before,{L"に",L"には",L"へ",L"へは",L"ここは",L"そこは",
                    L"店は",L"場所は",L"会場は",L"学校は",L"公園は",L"病院は",L"駅は",L"ホテルは"}) &&
                    !EndsAny(before,{L"急に",L"徐々に",L"新たに",L"先に",L"前に",L"一斉に",L"ついに",L"ために"});
                if (clothing || visitor || place) {
                    auto result=std::wstring(t);
                    result[0]=L'初';
                    result[3]=clothing ? L'着' : L'来';
                    return result;
                }
            }
            if (suffix.size()<2 || (suffix.front()!=L'み' && suffix.front()!=L'見')) return {};
            if (r!=L"はじめて" && (!Starts(r,L"はじめてみ") || t.size()<4 || t.substr(4)!=r.substr(5))) return {};
            if (r==L"はじめて" && t.size()!=3) return {};
            const auto rest=V(suffix).substr(1);
            const bool invite=Begins(rest,{L"ないか",L"ない？",L"ませんか",L"ましょう",L"よう",L"てください"}) ||
                              rest==L"ない";
            const bool action=Starting(before) || (invite && before.empty());
            const bool past=Starts(rest,L"た") && !Begins(rest,{L"たい",L"たら",L"たく",L"たが",L"たかっ"});
            const bool sight=(past || Begins(rest,{L"ました",L"て驚",L"てびっくり"}) ||
                              (!before.empty() && Starts(rest,L"る"))) && FirstSight(before);
            if (!action && (!sight || (before.empty() && !left.empty()))) return {};
            auto result=std::wstring(t);
            result[0]=action ? L'始' : L'初';
            if (result.size()>3) result[3]=action ? L'み' : L'見';
            return result;
        }
        // Also handle the second half when it remains a separate clause.
        if (r.size()>1 && t.size()==r.size() && t.substr(1)==r.substr(1) &&
            Begins(r,{L"みた",L"みる",L"みて",L"みな",L"みま",L"みよ"})) {
            if (t[0]==L'見' && Ends(before,L"始めて")) return std::wstring(r);
            if (t[0]==L'み' && Ends(before,L"初めて") && Begins(r,{L"みた",L"みる",L"みて",L"みま"}) &&
                !Begins(r,{L"みたい",L"みたく",L"みたが",L"みたかっ"}))
                return L"見"+std::wstring(r.substr(1));
        }
        return {};
    }

    // において marks the scope of a statement. A physical destination
    // followed by an instruction or a result still takes 置く.
    static std::wstring Place138(V r,V t,V left,V right) {
        if (Starts(r,L"おいて") && Starts(t,L"おいて") && left.empty() &&
            Begins(std::wstring(t.substr(3))+std::wstring(right.substr(0,8)),
                   {L"ある",L"ありま",L"あった",L"ありません"}))
            return L"置"+std::wstring(t.substr(1));
        // Keep a literal placement when there is both an object and a
        // concrete location. In particular, do not match an abstract 上.
        const auto kana=t.rfind(L"おいて");
        if (kana!=V::npos && r.size()>=t.size()-kana && Ends(r,t.substr(kana))) {
            const auto joined=std::wstring(Last(left,24))+std::wstring(t.substr(0,kana));
            const auto before=SincePause(joined);
            if (Has(before,{L"を",L"は"}) && EndsAny(before,{L"机に",L"棚に",L"玄関に",L"テーブルに",L"床に",
                L"枕元に",L"足元に",L"箱に",L"台に",L"の底に",L"の脇に",L"の左に",L"の右に",L"の横に",
                L"の表に",L"の裏に",L"の後ろに",L"の隅に",L"の端に",L"の手前に",L"の左寄りに",L"の右寄りに",
                L"机の上に",L"棚の上に",L"テーブルの上に",L"台の上に",L"床の上に",L"椅子の上に"}))
                return std::wstring(t).replace(kana,1,L"置");
        }
        const auto at=t.rfind(L"置いて");
        if (at==V::npos) return {};
        const auto suffix=t.substr(at+3);
        if (r.size()<suffix.size()+3 || !Ends(r,suffix) || r.substr(r.size()-suffix.size()-3,3)!=L"おいて") return {};
        const auto prefix=std::wstring(Last(left,24))+std::wstring(t.substr(0,at));
        auto before=SincePause(prefix);
        const auto after=std::wstring(suffix)+std::wstring(right.substr(0,15));
        if (Ends(before,L"ずに")) {
            if (!Begins(after,{L"くださ",L"下さ",L"もらえ",L"くれ",L"ほしい",L"いただけ"}) ||
                Has(before,{L"倒さず",L"重ねず",L"落とさず",L"壊さず",L"傾けず",L"傷つけず",L"曲げず",L"折らず",
                            L"机",L"テーブル",L"床",L"横",L"棚",L"隅",L"箱",L"向き"})) return {};
        } else {
            if (!Ends(before,L"に")) return {};
            before.remove_suffix(1);
            const bool institution=EndsAny(before,{L"学校",L"会社",L"大学",L"企業",L"組織"});
            if (!institution && !EndsAny(before,{L"会議",L"会合",L"審議",L"議論",L"交渉",L"対話",L"大会",L"試合",L"審査",
                L"総会",L"式典",L"質疑応答",L"発表会",L"学会",L"講演会",L"委員会",L"研修",L"活動",L"取引",L"選挙",
                L"授業",L"研究",L"調査",L"業務",L"分野",L"場面",L"場合",L"状況",L"時点",L"時代",
                L"歴史",L"社会",L"世界",L"日本",L"海外",L"国内",L"国外",L"当日",L"この件",L"本件",L"現代"})) return {};
            const bool formal=Begins(after,{L"重要",L"必要",L"優秀",L"優れ",L"一定",L"最も",L"特に",L"同じ",
                                             L"初めて",L"大切",L"不可欠",L"有効",L"代表",L"適用",L"今回",L"今後"});
            if (!formal && !(End(after) && !institution) && !Begins(after,{L"は",L"も",L"、"})) return {};
            if (institution && (Has(before,{L"を",L"物",L"道具",L"書類"}) || Starts(after,L"、"))) return {};
            if (Begins(after,{L"はなら",L"はいけ",L"は行け",L"はだめ",L"はダメ",L"ほしい",L"もいい",
                              L"も良い",L"もよい",L"もら",L"も大丈夫",L"もかま",L"も構"})) return {};
            if (Has(before,{L"荷物",L"拠点",L"本部",L"本社",L"事務所",L"本店",L"本拠",L"を置"})) return {};
        }
        return std::wstring(t).replace(at,1,L"お");
    }

    static std::wstring Dialogue138(V r,V t,V left,V right) {
        if (Begins(r,{L"はじめて",L"み"})) return FirstTime138(r,t,left,right);
        if (r.find(L"おいて")!=V::npos) return Place138(r,t,left,right);
        if (Starts(r,L"おまかせ") && Starts(t,L"おまかせ") &&
            Begins(std::wstring(t.substr(4))+std::wstring(right.substr(0,8)),{L"します",L"しました",L"いたし"}))
            return L"お任せ"+std::wstring(t.substr(4));
        return {};
    }

    // Only apply the corpus prior to a request with no object or topic.
    // Match the complete te-form and preserve the exact politeness ending.
    static std::wstring Request138(V r,V t,V left,V right) {
        if (!Is(left,{L"",L"どうぞ",L"ぜひ",L"是非",L"もう少し",L"もう一度",L"ちょっと",L"少し"})) return {};
        struct Entry { V reading, word; };
        static constexpr Entry verbs[] = {
#include "Grammar138Requests.inc"
        };
        for (size_t n=2;n<=9 && n<=r.size();++n) {
            if (r[n-1]!=L'て' && r[n-1]!=L'で') continue;
            const auto suffix=r.substr(n);
            if (t.size()<=suffix.size() || !Ends(t,suffix)) continue;
            const auto text=std::wstring(suffix)+std::wstring(right.substr(0,14));
            V rest=text;
            while (!rest.empty() && V(L"。！？!?…").find(rest.back())!=V::npos) rest.remove_suffix(1);
            if (!Is(rest,{L"ください",L"くださいね",L"くださいよ",L"くださいませんか",L"くださいますか",
                          L"もらえますか",L"もらえませんか",L"くれますか",L"くれませんか",
                          L"いただけますか",L"いただけませんか"})) continue;
            const auto key=r.substr(0,n);
            const auto it=std::lower_bound(std::begin(verbs),std::end(verbs),key,
                [](const Entry& e,V k){return e.reading<k;});
            if (it==std::end(verbs) || it->reading!=key) continue;
            const auto current=t.substr(0,t.size()-suffix.size());
            if (current.front()==it->word.front() || current.back()!=key.back()) return {};
            return std::wstring(it->word)+std::wstring(suffix);
        }
        return {};
    }
