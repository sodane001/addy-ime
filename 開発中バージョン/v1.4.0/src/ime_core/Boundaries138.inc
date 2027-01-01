    // Keep an earlier personal boundary, but do not suppress a split
    // because the user selected or pinned a candidate on its new parts.
    bool PersonalBoundary138(const std::wstring& source, const std::wstring& a,
                             const std::wstring& b, const std::wstring& c, bool learn) const {
        if (_userDict.empty() && (!learn || _learningDict.empty()) && _candPrefs.empty()) return false;
        if (Personal134(source,learn)) return true;
        for (size_t i=0;i+2<=source.size();++i) {
            for (size_t n=2;i+n<=source.size();++n) {
                if ((!i && n==a.size()) || (i==a.size() && n==b.size()) ||
                    (i==a.size()+b.size() && n==c.size())) continue;
                if (Personal134(source.substr(i,n),learn)) return true;
            }
        }
        return false;
    }

    // Recover a particle on the wrong side of an adjacent clause boundary.
    // The caller verified that all clause hints refer to this segmentation.
    bool RepairBoundary138(const std::wstring& reading, std::vector<std::wstring>& clauses,
                           bool learn, int flags) {
        using V = std::wstring_view;
        using G = AddyGrammar137;
        if (!G::Has(reading,{L"はいれ",L"もうけ",L"じゅうでん"}) &&
            !((flags&8) && G::Starts(reading,L"じゃあまって"))) return false;
        for (size_t i=0;i+1<clauses.size();++i) {
            const auto& first=clauses[i];
            const auto& next=clauses[i+1];
            const auto& left=_clauseHints[i].second;
            const auto& right=_clauseHints[i+1].second;
            if (first.size()+next.size()>30 || _numClauses.count(next)) continue;
            // Extend the protected kana quantity 一日 to 一日中 only. Its
            // value and spelling must stay exactly the same.
            const bool day=_numClauses.count(first)!=0;
            if (day && (!(flags&4) || first!=L"いちにち" || left!=L"一日" ||
                        !G::Starts(next,L"じゅうでん"))) continue;
            const V before=i ? V(_clauseHints[i-1].second) : V{};
            const V after=i+2<clauses.size() ? V(clauses[i+2]) : V{};
            std::wstring a,b,c,u,v,w;
            if ((flags&1) && first.size()>1 && left.size()>1 && first.back()==L'は' && left.back()==L'は' &&
                G::Begins(next,{L"いれる",L"いれた",L"いれない",L"いれなかっ",L"いれなく",L"いれま",L"いれそう"}) &&
                G::Starts(right,L"入れ") && !G::Ends(before,L"を")) {
                // Capacity (二人入れる) or access (サイトに入れない).
                // Keep the topic marker in 砂糖は入れない and similar requests.
                const V x=V(left).substr(0,left.size()-1);
                const auto continuation=next+std::wstring(after.substr(0,8));
                const bool count=x.size()>1 && x.back()==L'人' &&
                    x.substr(0,x.size()-1).find_first_not_of(L"一二三四五六七八九十百千何") == V::npos &&
                    G::EndsAny(first,{L"にんは",L"ふたりは",L"ひとりは"}) &&
                    G::Begins(next,{L"いれる",L"いれます",L"いれた",L"いれそう"});
                const bool access=G::EndsAny(x,{L"サイトに",L"ポータルに",L"マイページに",L"アカウントに",L"サーバーに",
                    L"チャットに",L"管理画面に",L"システムに",L"アプリに",L"会員ページに",L"ルームに"}) &&
                    G::Ends(first,L"には") && !G::Begins(continuation,{L"いれた",L"いれましょ",L"いれました"}) &&
                    !G::EndsAny(before,{L"データは",L"情報は",L"写真は",L"名前は",L"氏名は",L"文字は",L"画像は",L"住所は"}) &&
                    // は belongs to the topic before an instruction not to add
                    // something. Access problems can continue as ないです.
                    (!G::Starts(continuation,L"いれないで") || G::Begins(continuation,{L"いれないです",L"いれないでこま"})) &&
                    (!G::Starts(continuation,L"いれるな") || G::Starts(continuation,L"いれるなら"));
                if (!count && !access) continue;
                a=first.substr(0,first.size()-1); u=x;
                b=L"は"+next; v=right;
            } else if ((flags&1) && G::Starts(next,L"はいれ") && G::Starts(right,L"入れ")) {
                // An instruction to put an object in (or keep it out of)
                // a container, where は is the particle before 入れる.
                const bool container=G::EndsAny(left,{L"電子レンジに",L"冷凍庫に",L"冷蔵庫に",L"洗濯機に",L"食洗機に",
                    L"オーブンに",L"ゴミ箱に",L"かばんに",L"鞄に",L"財布に",L"容器に",L"ケースに",L"鍋に",
                    L"ボウルに",L"かごに",L"箱に",L"袋に",L"棚に",L"缶に",L"瓶に",L"ポケットに",L"口に"});
                const bool content=G::EndsAny(left,{L"名前",L"氏名",L"日付",L"文字",L"ロゴ",L"模様",L"砂糖",L"塩",
                    L"氷",L"ミルク",L"卵",L"牛乳",L"薬味",L"ネギ",L"わさび",L"パスワード"});
                if (!container && !content) continue;
                if (!G::Begins(next,{L"はいれないで",L"はいれて"}) &&
                    !(container && G::EndsAny(before,{L"を",L"は",L"も"}) && G::Starts(next,L"はいれな"))) continue;
                a=first+L"は"; u=left+L"は";
                b=next.substr(1); v=right;
            } else if ((flags&2) && G::Starts(next,L"もうけ") && G::Begins(right,{L"設け",L"儲け"})) {
                // 予約も | 受ける, as opposed to 場所を | 設ける.
                const bool object=G::EndsAny(left,{L"予約",L"注文",L"依頼",L"相談",L"質問",L"苦情",L"指摘",L"問い合わせ",
                    L"試験",L"面接",L"検査",L"診察",L"治療",L"手術",L"研修",L"講義",L"授業",L"講習",
                    L"指導",L"説明",L"支援",L"影響",L"被害",L"批判",L"取材",L"申請",L"招待",L"警告",L"罰"});
                const bool audience=G::EndsAny(left,{L"子供に",L"子どもに",L"お子さんに",L"小学生に",L"学生に",L"女性に",
                    L"男性に",L"若者に",L"お客さんに",L"高齢者に",L"大人に",L"生徒に",L"観客に",L"家族に",L"友達に"});
                if (!object && !audience) continue;
                if (!G::Begins(next,{L"もうける",L"もうけた",L"もうけて",L"もうけな",L"もうけま",L"もうけられ"})) continue;
                a=first+L"も"; u=left+L"も";
                b=next.substr(1); v=L"受"+right.substr(1);
            } else if ((flags&8) && i==0 && first==L"じゃ" && left==L"じゃ" && G::Starts(reading,L"じゃあまって") &&
                       G::Starts(next,L"あまって") && G::Starts(right,L"余って")) {
                // In a short reply a speaker can promise to wait. Leave
                // 余っている材料 and questions about leftovers alone.
                auto tail=V(reading).substr(first.size()+V(L"あまって").size());
                while (!tail.empty() && V(L"。！!…").find(tail.back())!=V::npos) tail.remove_suffix(1);
                if (!G::Is(tail,{L"",L"る",L"るね",L"るよ",L"るから",L"るからね",L"ます",L"ますよ",L"ますね",
                                 L"て",L"てね",L"てよ",L"てください",L"ください",L"いよう"})) continue;
                a=L"じゃあ"; u=a;
                b=next.substr(1); v=L"待"+right.substr(1);
            } else if ((flags&4) && G::Is(left,{L"一晩",L"ひと晩",L"一日",L"夜",L"日曜",L"土曜"}) &&
                       G::Starts(next,L"じゅうでん") && G::Starts(right,L"充電")) {
                // 一晩中 | 電気が...  Require a lighting predicate, and never
                // reinterpret 充電した, 充電器を買う, etc.
                const auto tail=next+std::wstring(after);
                const bool outage=G::Has(before,{L"停電",L"台風",L"落雷",L"地震",L"真っ暗"});
                if (!(outage && G::Starts(tail,L"じゅうでんきがつかえ")) &&
                    !G::Begins(tail,{L"じゅうでんきがつい",L"じゅうでんきがつかな",L"じゅうでんきがきえ",
                                     L"じゅうでんきがとま",L"じゅうでんきをつけ",L"じゅうでんきをけし"})) continue;
                if (G::Has(reading,{L"すまほ",L"けいたい",L"ばってりー",L"けーぶる",L"でんち",
                                    L"ぱそこん",L"あだぷた",L"たぶれっと",L"すまーとふぉん"})) continue;
                // 充電気 is a malformed compound. A valid 充電器 should
                // stay intact unless a power outage is also mentioned.
                if (!outage && (day || G::Begins(right,{L"充電器",L"充電機"}))) continue;
                constexpr size_t n=V(L"じゅうでんきが").size();
                if (next.size()!=n) {
                    if (next!=L"じゅうでん" || after.size()<=2 || _numClauses.count(clauses[i+2])) continue;
                    const auto& third=_clauseHints[i+2].second;
                    if (!G::Begins(third,{L"気が",L"気を"})) continue;
                    c=after.substr(2); w=third.substr(2);
                    if (G::Starts(c,L"つい") && G::Starts(w,L"付い")) w=c;
                }
                a=first+L"じゅう"; u=left+L"中";
                b=tail.substr(3,n-3); v=L"電気"+tail.substr(n-1,1);
            } else continue;
            const auto source=first+next+(c.empty() ? std::wstring() : clauses[i+2]);
            if (a.empty() || b.empty() || a+b+c!=source || source.size()>36) continue;
            ReloadUserDictIfChanged();
            if (learn) ReloadLearningIfChanged();
            ReloadCandPrefsIfChanged();
            if (Personal134(reading,learn) || PersonalBoundary138(source,a,b,c,learn) ||
                Personal134(first,learn) || Personal134(next,learn) ||
                (!c.empty() && Personal134(clauses[i+2],learn)) ||
                WordsOf1210(a,u).empty() || WordsOf1210(b,v).empty() ||
                (!c.empty() && WordsOf1210(c,w).empty())) continue;
            if (day) {
                if (a!=L"いちにちじゅう" || u!=L"一日中") continue;
                if (std::count(clauses.begin(),clauses.end(),first)==1) _numClauses.erase(first);
                _numClauses.insert(a);
            }
            clauses[i]=a;
            clauses[i+1]=b;
            _clauseHints[i]={a,u};
            _clauseHints[i+1]={b,v};
            if (!c.empty()) {
                clauses[i+2]=c;
                _clauseHints[i+2]={c,w};
            }
            _clauseList=clauses;
            _clauseHintsTick=GetTickCount64();
            return true;
        }
        return false;
    }
