#pragma once

// A past-tense predicate often occupies a separate clause. Use the case
// marker, its noun and the continuation of the sentence together.
struct AddyGrammar138Roles : AddyGrammar137 {
    static wchar_t Atta(V reading, V word, V left, V next) {
        if (!Begins(reading,{L"あった",L"あって"}) || word.size()!=reading.size() ||
            word.substr(1)!=reading.substr(1) || V(L"あ会合逢").find(word.front())==V::npos) return 0;
        const auto tail=std::wstring(reading.substr(2))+std::wstring(next.substr(0,12));
        V l=Last(left,32);
        const auto cut=l.find_last_of(L"。、！？!?");
        if (cut!=V::npos) l.remove_prefix(cut+1);
        if (l.size()<2) return 0;
        const auto role=l.back();
        const auto noun=l.substr(0,l.size()-1);
        if (word.front()!=L'あ') {
            // The subject of an event or a reported opinion is followed by
            // ある. Keep 合っている and nouns such as サイズ or 予定.
            if (Begins(tail,{L"てい",L"てる",L"ており",L"ておら",L"ていた",L"てない",L"てなかっ"})) return 0;
            if ((role==L'が' || role==L'も' || role==L'は') &&
                (EndsAny(noun,{L"会見",L"説明会",L"打ち合わせ",L"面接",L"試合",L"会議",L"大会",L"発表",L"会合",L"放送",
                    L"投票",L"集会",L"公演",L"研修",L"地震",L"災害",L"停電",L"断水",L"火災",L"事故",L"事件",L"騒ぎ",
                    L"異常",L"混乱",L"変更",L"修正",L"連絡",L"報告",L"相談",L"質問",L"苦情",L"依頼",L"問い合わせ",
                    L"指摘",L"要望",L"申し出",L"提案",L"発言",L"抗議",L"反応",L"注文",L"通知",L"指示",L"予告",L"電話"}) ||
                 EndsAny(noun,{L"との意見",L"という意見",L"から意見",L"という話",L"との話",L"からの話"}))) return L'あ';
            if (role==L'に' && EndsAny(noun,{L"家",L"実家",L"うち",L"部屋",L"台所",L"本棚",L"棚",L"机",L"押し入れ",
                L"物置",L"庭",L"店",L"学校",L"公園",L"駅前",L"近く",L"そこ",L"ここ"}) &&
                Begins(tail,{L"たのと似",L"たのと同",L"たのとそっくり",L"たのはこれ",L"たものを持",L"た本"})) return L'あ';
            if (role==L'と' && EndsAny(noun,{L"ない",L"です",L"ます",L"だった",L"である",L"ません"}) &&
                Has(l,{L"には",L"紙に",L"記事に",L"手紙に",L"説明に",L"貼り紙に"})) return L'あ';
            return 0;
        }
        if (role==L'が' && EndsAny(noun,{L"サイズ",L"寸法",L"形",L"角度",L"高さ",L"計算",L"辻褄",L"ピント",
            L"目盛り",L"タイミング",L"息",L"意見",L"数",L"リズム",L"調子",L"条件",L"目",L"趣味",L"都合"}) &&
            (Has(l,{L"ぴったり",L"ピッタリ"}) || Begins(tail,{L"ている",L"てる",L"ていた",L"ていない",L"ておらず",L"ています"}))) return L'合';
        if (role==L'に' && EndsAny(noun,{L"体",L"体格",L"体質",L"身長",L"体型",L"大きさ",L"年齢",L"能力",L"レベル",
            L"目的",L"条件",L"予算",L"気候",L"気温",L"季節",L"時代",L"用途",L"好み",L"生活",L"自分",L"状況",L"環境"}) &&
            Begins(tail,{L"たものを選",L"た方法",L"たやり方",L"た服",L"たサイズ",L"た靴",L"た色",L"たプラン",L"た練習",
                L"た運動",L"た食事",L"た仕事",L"たトレーニング",L"たコース",L"た製品",L"た対策"})) return L'合';
        if ((role==L'と' || role==L'に') &&
            EndsAny(noun,{L"友達",L"友人",L"同級生",L"同僚",L"上司",L"先生",L"社長",L"部長",L"先輩",L"後輩",
                L"お客さん",L"お客様",L"彼女",L"彼",L"父",L"母",L"祖父",L"祖母",L"兄",L"弟",L"姉",L"妹"}) &&
            (Is(tail,{L"た",L"たよ",L"たの",L"たら",L"たことがある",L"てきた",L"ていた"}) ||
             Begins(tail,{L"たら伝",L"たら言",L"て話",L"てから帰"}))) return L'会';
        return 0;
    }

    // A spatial instruction can span two clauses or be a single clause.
    static std::wstring Edge(V reading, V word, V left, V right) {
        if (!Starts(reading,L"はし") || !Begins(word,{L"橋",L"箸",L"はし",L"端"})) return {};
        const size_t prefix=word.front()==L'は' ? 2 : 1;
        const auto tail=std::wstring(word.substr(prefix))+std::wstring(right.substr(0,14));
        if (!Begins(tail,{L"によって",L"に寄って",L"に寄り",L"によりま",L"による",L"に寄る"})) return {};
        if (!Has(Last(left,12),{L"少し",L"ちょっと",L"もっと",L"道の",L"廊下の",L"通路の",L"右",L"左",L"もう一歩"}) &&
            word.front()!=L'端') return {};
        if ((left.empty() && tail==L"によって") ||
            Begins(tail,{L"によって異",L"によって変",L"によって違",L"によっては",L"によると"})) return {};
        auto out=std::wstring(L"端")+std::wstring(word.substr(prefix));
        if (Starts(out,L"端によ")) out[2]=L'寄';
        return out;
    }
};
