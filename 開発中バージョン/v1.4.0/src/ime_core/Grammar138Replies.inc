// An actual boundary has already been found. Never split a potential
    // compound such as 配送 or 運送 to force an acknowledgement.
    static std::wstring Reply138(V r,V t,V left,V right) {
        if (!left.empty() || right.empty() || right.size()>22 || t==r) return {};
        const bool repeated=r==L"うんうん" && Is(t,{L"ウンウン",L"運運",L"雲雲"});
        const bool yes=r==L"うん" && Is(t,{L"運",L"雲",L"ウン",L"生ん"});
        const bool polite=r==L"はい" && Is(t,{L"杯",L"灰",L"肺",L"排",L"ハイ"});
        const bool agreement=r==L"そうそう" && Is(t,{L"早々",L"葬送",L"草々",L"草創"});
        const bool sudden=r==L"あっ" && Is(t,{L"アッ",L"会っ",L"合っ",L"圧"});
        if (!repeated && !yes && !polite && !agreement && !sudden) return {};
        if (Starts(right,L"、")) right.remove_prefix(1);
        while (!right.empty() && V(L"。！？!?…").find(right.back())!=V::npos) right.remove_suffix(1);
        if (right.empty() || right.find_first_of(L"、。！？!?")!=V::npos) return {};
        // Keep 運がいい, 灰みたい, 早々に and 葬送の... intact. Wording
        // about good or bad luck is ambiguous even without a particle.
        if (Begins(right,{L"が",L"は",L"を",L"に",L"の",L"もらえ",L"で",L"と",L"から",L"まで",L"へ",L"だけ",L"なら"}))
            return {};
        if (yes && Begins(right,{L"いい",L"良",L"悪",L"強",L"弱",L"なかっ",L"ない",L"無",L"ある",L"有",L"使",
                                 L"尽",L"任",L"試",L"まかせ",L"開",L"付",L"つき",L"向",L"落"})) return {};
        if (polite && Begins(right,{L"みたい",L"色",L"皿",L"入り",L"がん",L"癌",L"炎"})) return {};
        if (sudden && Begins(right,{L"て",L"た",L"ちゃ",L"ちま"})) return {};
        const bool common=Begins(right,{L"そうだ",L"そっか",L"分かっ",L"わかっ",L"了解",L"大丈夫",L"ほんと",L"本当",
             L"そうか",L"もちろん",L"おはよう",L"ありがとう",L"ごめん",L"お願い",L"よろしく",L"いいよ",L"いいね",
             L"そっち",L"それだ",L"これだ",L"そうそう",L"まだだ",L"もういい",L"助か",L"お疲れ",L"おやすみ",
             L"承知",L"かしこまり",L"なるほど",L"そうです",L"そうし",L"お任せ",L"やっぱり",L"またね",L"また明日",
             L"いいと思う",L"いらない",L"たぶん",L"オッケー",L"オーケー",L"バイバイ",L"じゃあね"});
        const bool chat=EndsAny(right,{L"よ",L"ね",L"かな",L"かも",L"だよ",L"んだ",L"てる",L"でる",L"てね",L"てた",
                            L"てて",L"だね",L"けど",L"だって",L"でしょう",L"っけ",L"よな"});
        if (common) return std::wstring(r);
        if (agreement && t==L"早々" && !chat) return {};
        // Require an action in the reply. A bare noun such as 運 or 灰
        // preceding another noun is insufficient.
        for (int i=0;i<2;++i) {
            const size_t size=right.size();
            for (V p:{L"ちょっと",L"あとで",L"後で",L"もうすぐ",L"これから",L"すぐに",L"すぐ",L"もう",L"まだ",
                     L"たぶん",L"さっき",L"ちゃんと",L"明日",L"今日",L"今",L"ここに",L"そこに",L"駅に",L"家に"}) {
                if (Starts(right,p)) {right.remove_prefix(p.size());break;}
            }
            if (size==right.size()) break;
        }
        if (right.empty()) return {};
        if (Begins(right,{L"行",L"来",L"見",L"聞",L"読",L"知",L"覚",L"分か",L"送",L"届",L"受け取",L"取れ",
             L"渡",L"確認",L"待",L"向か",L"出",L"帰",L"乗",L"降",L"会え",L"着",L"迎え",L"買",L"食べ",L"飲",
             L"作",L"片付",L"持",L"頼",L"寝",L"起き",L"連絡",L"電話",L"終わ",L"疲れ",L"やっ",L"やる",
             L"でき",L"いる",L"もらっ",L"あった",L"しまっ",L"いく",L"きた",L"くる",L"これる",L"みて",L"みた",L"きいて"}) &&
            (chat || EndsAny(right,{L"た",L"ない",L"く",L"う",L"る",L"む",L"す",L"て",L"いた",L"だ",L"たい",
                                  L"です",L"ます",L"ません",L"ました",L"ましたか",L"ますか",L"ください"})))
            return std::wstring(r);
        return {};
    }
