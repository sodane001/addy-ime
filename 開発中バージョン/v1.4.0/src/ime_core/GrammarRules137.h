#pragma once
#include <initializer_list>
#include <string>
#include <string_view>
#include "Collocation.h"

// Syntactic evidence for homophones. The caller may only bring forward an
// existing spelling with exactly the requested ending. No new word here can
// become a candidate, and no entry stores a whole input sentence.
struct AddyGrammar137 {
    using V = std::wstring_view;
    using List = std::initializer_list<V>;

    static bool Starts(V s, V p) { return s.size() >= p.size() && s.substr(0,p.size()) == p; }
    static bool Ends(V s, V p) { return s.size() >= p.size() && s.substr(s.size()-p.size()) == p; }
    static bool Begins(V s, List set) { for (V p : set) if (Starts(s,p)) return true; return false; }
    static bool Has(V s, List set) { for (V p : set) if (s.find(p) != V::npos) return true; return false; }
    static bool Is(V s, List set) { for (V p : set) if (s == p) return true; return false; }
    static bool EndsAny(V s, List set) { for (V p : set) if (Ends(s,p)) return true; return false; }
    static V Last(V s, size_t size) { return s.size() <= size ? s : s.substr(s.size()-size); }
    static bool Han(wchar_t c) { return c >= L'一' && c <= L'鿿'; }

    // Keep the surface immediately before a case marker. A short manner
    // adverb can intervene, but do not cross another predicate or a pause.
    struct Cases {
        V raw, wo, ga, ni, de, to;
        explicit Cases(V left) : raw(Last(left,28)) {
            auto cut = raw.find_last_of(L"。、！？!?…");
            if (cut != V::npos) raw.remove_prefix(cut+1);
            V s = raw;
            for (V x : {L"きちんと",L"しっかり",L"ゆっくり",L"丁寧に",L"ていねいに",L"少しずつ",
                        L"少し",L"一斉に",L"いっせいに",L"毎朝",L"毎日",L"自動で",L"長く",L"強く",
                        L"よく",L"もっと",L"すぐに",L"ちゃんと",L"しばらく",L"正確に",L"先に"}) {
                if (!Ends(s,x) || s.size() <= x.size()) continue;
                auto prefix = s.substr(0,s.size()-x.size());
                if (V(L"をがはもにでと").find(prefix.back()) == V::npos) continue;
                s = prefix;
                break;
            }
            if (s.empty()) return;
            V noun=s.substr(0,s.size()-1);
            switch (s.back()) {
            case L'を': wo=noun; break;
            case L'が': case L'は': case L'も': ga=noun; break;
            case L'に': ni=noun; break;
            case L'で': de=noun; break;
            case L'と': to=noun; break;
            }
        }
        static bool Noun(V value, List words) {
            for (V w : words) {
                if (!Ends(value,w)) continue;
                if (w.size()==1 && Han(w[0]) && value.size()>1 && Han(value[value.size()-2])) continue;
                return true;
            }
            return false;
        }
        bool Object(List words) const { return Noun(wo,words); }
        bool Subject(List words) const { return Noun(ga,words); }
        bool Direction(List words) const { return Noun(ni,words); }
    };

    // Common compound clause readings need the same test as a verb on its
    // own: 電気を|つけた and 電気をつけた share the same argument.
    static std::wstring Choose(V reading, V top, V left, V right, V nextReading) {
        if (reading.size()<2 || top.empty()) return {};
        const V before=Last(left,32), after=right.substr(0,28);
        if (Starts(reading,L"いたい") && Starts(top,L"痛い") &&
            EndsAny(before,{L"にいて",L"ずっといて",L"一緒にいて",L"ずっと見て",L"眠って"}) &&
            Has(before,{L"ずっと",L"いつまでも",L"まだ",L"もう少し",L"まで",L"しばらく"}) &&
            !Has(before,{L"腰",L"首",L"背中",L"傷",L"けが"})) return L"いたい"+std::wstring(top.substr(2));
        if (Starts(reading,L"ときに") && Starts(top,L"ときに") && !before.empty()) {
            // Conditional と + 気に, as distinguished from 時に + a verb.
            // Retain the temporal reading for その時に and a past modifier.
            const V tail=reading.size()>3 ? reading.substr(3) : nextReading;
            if (V(L"るうくぐすつぬぶむい").find(before.back())!=V::npos &&
                !EndsAny(before,{L"したい",L"たい",L"欲しい",L"いい",L"良い"}) &&
                Begins(tail,{L"ならない",L"ならなく",L"なってしま",L"なってき",L"なっている",L"なりすぎ"}))
                return L"と気に"+std::wstring(top.substr(3));
        }
        if (Starts(reading,L"はじめて") && Starts(top,L"始めて") &&
            (Begins(reading.substr(4),{L"した",L"する",L"しよ",L"でき",L"やっ",L"やる"}) ||
             (reading.size()==4 && Begins(nextReading,{L"した",L"する",L"しよ",L"やっ",L"やる"})))) {
            return L"初めて"+std::wstring(top.substr(3));
        }
        if (reading==L"はなし" && top==L"話" && !before.empty() &&
            (before.back()==L'を' || before.back()==L'て' || EndsAny(before,{L"ながら",L"しっかり",L"詳しく",L"直接"})) &&
            Begins(after,{L"、",L"合い",L"終え",L"続け"})) return L"話し";
        if (Begins(reading,{L"いたい",L"いたかっ",L"いたく"}) && Begins(top,{L"いたい",L"いたかっ",L"いたく"}) && EndsAny(before,{L"して",L"って",L"えて",L"れて"}) &&
            Has(before,{L"靴擦れ",L"靴ずれ",L"捻挫",L"火傷",L"やけど",L"腫れ",L"怪我",L"けが",L"骨折",L"擦りむ",L"すりむ"}))
            return L"痛"+std::wstring(top.substr(2));
        if (Starts(reading,L"みせ") && Starts(top,L"見せ") && EndsAny(before,{L"て",L"で"}) &&
            Has(before,{L"いつか",L"絶対",L"今度こそ",L"必ず",L"きっと"}) &&
            !Has(before,{L"写真",L"動画",L"画面",L"映像",L"家族",L"友達",L"親に"}))
            return L"みせ"+std::wstring(top.substr(2));

        // Only split at an identical literal particle inside the candidate.
        // A verb's okurigana often contain に / で too. Never detach them if
        // the remainder is too short or the spelling has no matching marker.
        V r=reading,t=top,prefix;
        std::wstring joined;
        if (Starts(reading,L"によ") && Starts(top,L"に") && !before.empty()) {
            joined=std::wstring(before)+L"に";
            prefix=top.substr(0,1); r=reading.substr(1); t=top.substr(1);
        } else if (reading.size()>=4 && top.size()>=4) {
            for (size_t j=top.size()-2; j>0; --j) {
                if (V(L"をがはにで").find(top[j])==V::npos || j+3>top.size()) continue;
                const auto k=reading.rfind(top[j],reading.size()-3);
                if (k==V::npos || !k || k<j || !Han(top.front())) continue;
                if (reading.size()-k < top.size()-j) continue;
                prefix=top.substr(0,j+1);r=reading.substr(k+1);t=top.substr(j+1);break;
            }
        }
        if (r.empty() || t.empty()) return {};
        const Cases c(!joined.empty() ? V(joined) : prefix.empty() ? before : prefix);
        const auto propose=[&](V yomi, wchar_t klass, V target, List sources)->std::wstring {
            if (!Starts(r,yomi)) return {};
            const auto ending = r.substr(yomi.size());
            if (ending.empty() || !CollocationTable::ConjOk(klass,ending,yomi.size())) return {};
            for (auto source : sources) {
                if (!Starts(t,source) || t.substr(source.size())!=ending) continue;
                return std::wstring(prefix)+std::wstring(target)+std::wstring(ending);
            }
            return {};
        };

        switch (r[0]) {
        case L'よ':
            if (r==L"よっては" && !c.ni.empty() && !Has(before,{L"酒",L"飲み",L"ワイン",L"ビール"}))
                return propose(L"よ",L'r',L"よ",{L"酔",L"依",L"因",L"拠"});
            if (c.Direction({L"前",L"前方",L"後方",L"右側",L"左側",L"真ん中",L"中央"}) &&
                Has(before,{L"重心",L"体重",L"バランス",L"少し",L"もっと",L"一歩",L"体が"}))
                return propose(L"よ",L'r',L"寄",{L"よ",L"依",L"因"});
            if (c.Direction({L"車",L"自転車",L"ロッカー"}) && Begins(after,{L"荷物",L"鞄",L"かばん",L"財布",L"忘れ物"}) &&
                Has(before,{L"帰り",L"ちょっと",L"途中",L"一度"}))
                return propose(L"よ",L'r',L"寄",{L"よ",L"酔"});
            if (Starts(r,L"よっ") || Starts(r,L"よい") || Starts(r,L"よう") ||
                Starts(r,L"よわ") || Starts(r,L"よえ")) {
                const bool sickness = c.Direction({L"船",L"バス",L"車",L"乗り物",L"飛行機",L"酒",L"ワイン",L"ビール"}) &&
                    (Begins(r,{L"よった",L"よいやす",L"よわ",L"よえ"}) ||
                     Has(after,{L"気分",L"吐",L"甲板",L"休",L"ふらふら",L"酔い止め"}));
                if (sickness || (Has(before,{L"酒",L"ワイン",L"ビール",L"飲みすぎ",L"飲み過ぎ",L"泥酔"}) &&
                    !EndsAny(before,{L"に",L"へ"})))
                    return propose(L"よ",L'w',L"酔",{L"寄",L"よ"});
            }
            // に + よる can also introduce an attribution (報道によると).
            if (((c.Direction({L"席",L"窓口",L"受付",L"事務所",L"売店",L"お店",L"薬局",L"コンビニ",L"ロッカー",L"実家",
                             L"玄関",L"カウンター",L"右",L"左",L"後ろ",L"端",L"真ん中",L"手前",L"脇",L"奥",L"中央"}) &&
                 (Has(before,{L"後で",L"あとで",L"ちょっと",L"ついで",L"帰り",L"これから",L"今から",L"先に",L"すぐ",L"もう少し",L"重心"}) ||
                  c.Direction({L"右",L"左",L"後ろ",L"端",L"真ん中",L"手前",L"脇",L"奥",L"中央"})) &&
                 !Has(before,{L"座る",L"選ぶ",L"どの",L"決まる",L"種類"})) ||
                c.Direction({L"渡し",L"届け",L"返し",L"取り",L"受け取り",L"預け",L"迎え",L"買い",L"見舞い",L"挨拶"})) &&
                !Begins(r,{L"よれば",L"よると",L"よるもの",L"よっては",L"よるちが",L"よってことな"}) &&
                !Begins(after,{L"と、",L"異な",L"違",L"変わ",L"決ま"}))
                return propose(L"よ",L'r',L"寄",{L"よ",L"依",L"因",L"拠"});
            break;
        case L'と':
            if ((c.Object({L"文集",L"書類",L"レポート",L"答案用紙",L"資料",L"帳票",L"紙",L"原稿",L"伝票",L"プリント"}) ||
                 (Has(before,{L"文集",L"書類",L"冊子",L"原稿",L"プリント"}) &&
                  Has(before,{L"ホチキス",L"糸で",L"針で",L"ひもで",L"製本",L"自分たちで"}))) &&
                !Has(before,{L"パソコン",L"画面",L"ファイル",L"ソフト",L"ウィンドウ",L"タブ",L"PDF"}))
                return propose(L"とじ",L'1',L"綴じ",{L"閉じ"});
            if (c.Object({L"栄養",L"栄養素",L"栄養分",L"糖質",L"脂質",L"炭水化物",
                          L"ビタミン",L"ミネラル",L"鉄分",L"カルシウム",L"食物繊維",L"カロリー",L"塩分"}))
                return propose(L"と",L'r',L"摂",{L"取"});
            if ((c.Object({L"人材",L"新人",L"応募者",L"彼",L"彼女",L"学生",L"候補者"}) &&
                 Has(before,{L"面接",L"入社試験",L"採用",L"求人",L"募集",L"新卒"})) ||
                (c.Object({L"水",L"土",L"砂",L"氷",L"石",L"葉",L"便",L"尿"}) &&
                 Has(before,{L"調査",L"解析",L"検査",L"分析",L"検診",L"試験",L"井戸から"})))
                return propose(L"と",L'r',L"採",{L"取",L"と"});
            if (c.Object({L"標本",L"試料",L"検体",L"サンプル",L"組織片",L"鉱石",L"歯型",L"指紋",L"血液",L"花粉",L"卵子",
                          L"昆虫",L"薬草",L"山菜",L"キノコ",L"きのこ",L"野草",L"貝殻",L"ワカメ",L"昆布",L"苗木",L"種子"}) &&
                !Has(before,{L"カメラ",L"写真",L"動画",L"映像"}))
                return propose(L"と",L'r',L"採",{L"取",L"と",L"捕"});
            if ((Has(before,{L"通話",L"電話の内容",L"会話の内容",L"音声"}) &&
                 Has(before,{L"自動",L"設定",L"マイク",L"録音"}) && !Has(before,{L"メモ",L"筆記"})) ||
                (c.Object({L"授業",L"講義",L"会議",L"音",L"声",L"発言",L"話",L"ラジオ",L"音声",L"放送",L"ドラマ",L"番組"}) &&
                 (Has(after,{L"聞き返",L"聴き返",L"聞き直",L"録音",L"再生",L"再放送"}) ||
                  Has(before,{L"録音",L"マイク",L"レコーダー",L"タイマー",L"予約録画"}))) ||
                (Starts(r,L"とりだめ") && Has(before,{L"テレビ",L"ドラマ",L"放送",L"番組",L"アニメ"})))
                return propose(L"と",L'r',L"録",{L"取",L"と",L"撮"});
            if ((c.Object({L"内部",L"全景",L"記念写真",L"顔写真",L"ポートレート",L"映像",L"動画",L"写真",L"風景"}) &&
                 Has(before,{L"カメラ",L"撮影",L"レンズ",L"シャッター",L"写真",L"動画"})) ||
                (Starts(r,L"とりかた") && EndsAny(c.raw,{L"写真の",L"動画の",L"夜景の",L"映像の"})))
                return propose(L"と",L'r',L"撮",{L"取",L"と"});
            if (c.Object({L"自由席",L"指定席",L"座席",L"窓側の席",L"階席",L"チケット",L"予約",L"番号札",L"整理券",L"休暇",L"資格"}))
                return propose(L"と",L'r',L"取",{L"撮",L"採",L"録",L"摂"});
            break;
        case L'つ':
            if (c.Direction({L"お湯",L"湯",L"ぬるま湯",L"ホルマリン",L"消毒液",L"薬液",L"溶液",L"洗浄液",L"漂白剤",L"アルコール"}) ||
                (c.Direction({L"水",L"塩水",L"熱湯"}) && Has(after,{L"ふやか",L"洗",L"汚れ",L"選別",L"油を",L"アク",L"灰汁"})))
                return propose(L"つけ",L'1',L"浸け",{L"漬け",L"付け",L"つけ",L"着け"});
            if (c.Direction({L"ぬか床",L"ぬか",L"糠",L"みそ",L"味噌",L"醤油",L"しょうゆ",L"たれ",L"タレ",L"甘酢",L"漬け汁"}) &&
                (Has(after,{L"冷蔵庫",L"寝か",L"味",L"一晩",L"冷や"}) || Has(before,{L"野菜",L"魚",L"肉",L"きゅうり",L"大根"})))
                return propose(L"つけ",L'1',L"漬け",{L"浸け",L"付け",L"つけ"});
            if ((c.Object({L"照明",L"明かり",L"灯り",L"電灯",L"ライト",L"ランプ",L"蛍光灯",L"街灯",L"ヘッドライト"}) &&
                 !Has(before,{L"センサー",L"防犯",L"取り付け",L"よけ",L"天井に",L"壁に",L"玄関に",L"庭に"})) ||
                (c.Object({L"火",L"テレビ",L"電気"}) && Begins(r,{L"つけっぱなし",L"つけたまま",L"つけにく"})))
                return propose(L"つけ",L'1',L"点け",{L"付け",L"着け",L"つけ"});
            if (c.Subject({L"照明",L"明かり",L"灯り",L"電灯",L"ライト",L"ランプ",L"蛍光灯",L"街灯",L"ヘッドライト"}) &&
                Has(before,{L"一斉に",L"いっせいに",L"次々",L"突然",L"急に",L"ようやく",L"停電"}))
                return propose(L"つ",L'k',L"点",{L"付",L"つ",L"着"});
            if (c.Object({L"安全帯",L"シートベルト",L"防具",L"ネックレス",L"イヤリング",L"腕時計",L"ヘルメット",L"ゴーグル"}) &&
                !Has(before,{L"壁",L"車体",L"自転車",L"バイク"}))
                return propose(L"つけ",L'1',L"着け",{L"付け",L"つけ",L"聞け"});
            break;
        case L'み':
            if (c.Direction({L"医者",L"医師",L"主治医",L"獣医",L"お医者さん",L"獣医さん",L"歯医者さん"}) &&
                !Has(before,{L"写真",L"画像",L"動画",L"資料",L"書類",L"結果",L"レントゲン"}) &&
                Has(before,{L"患部",L"けが",L"怪我",L"傷",L"風邪",L"病気",L"具合",L"痛",L"熱",L"ペット",L"犬を",L"猫を",L"子供を",L"子どもを"}))
                return propose(L"みせ",L'1',L"診せ",{L"見せ",L"みせ"});
            if ((c.Object({L"子ども",L"子供",L"赤ちゃん",L"孫",L"留守",L"犬",L"猫"}) &&
                 Has(before,{L"母に",L"父に",L"両親に",L"家族に",L"姉に",L"妹に",L"友人に",L"夫に",L"妻に",L"知人に",L"近所の人に"}) &&
                 !Has(before,{L"病院",L"医師",L"先生",L"診察"})) ||
                (c.Subject({L"症状",L"反応",L"変化",L"異常",L"効果",L"傾向",L"兆候",L"結果",L"違い"}) && Starts(r,L"みられ")) ||
                (c.Object({L"減り具合",L"進み具合",L"動き",L"映像",L"表情",L"状態"}) &&
                 !Has(before,{L"医者",L"医師",L"病院",L"診",L"術後",L"患者",L"けが",L"怪我",L"治療",L"症状",L"患部",L"傷"})))
                return propose(L"み",L'1',L"見",{L"診",L"看",L"観"});
            if (Has(before,{L"医者に",L"医師に",L"主治医に",L"病院で",L"診療所で",L"小児科で",L"内科で",L"歯科で"}) &&
                (c.Object({L"傷",L"患部",L"捻挫",L"子ども",L"子供",L"患者",L"歯",L"けが",L"怪我"}) ||
                 Begins(after,{L"もらう",L"もらっ",L"もらい",L"いただ"})))
                return propose(L"み",L'1',L"診",{L"見",L"観"});
            break;
        case L'か':
            if (Starts(r,L"かいせつし") && Starts(t,L"解説し") &&
                c.Object({L"口座",L"支店",L"支局",L"事務所",L"分室",L"窓口",L"無線局",L"営業所",L"相談所"}))
                return std::wstring(prefix)+L"開設"+std::wstring(t.substr(2));
            if (c.Object({L"根拠",L"配慮",L"説得力",L"信頼性",L"具体性",L"信ぴょう性",L"整合性",L"客観性",L"公平性",
                          L"正確さ",L"正確性",L"常識",L"礼儀",L"礼",L"節度",L"冷静さ",L"精彩",L"集中力",L"注意力"}))
                return propose(L"か",L'k',L"欠",{L"書",L"描",L"か",L"掻"});
            if (c.Object({L"謝辞",L"謝罪文",L"文章",L"見出し",L"原稿",L"レポート",L"手紙",L"宛名",L"住所",L"返事",L"報告書"}))
                return propose(L"か",L'k',L"書",{L"描",L"欠",L"か"});
            if (c.Object({L"顔",L"髪",L"背中",L"頭",L"皮膚",L"腕",L"首"}) &&
                Has(before,{L"かゆ",L"痒",L"虫刺され",L"むずむず",L"爪",L"照れくさ"}))
                return propose(L"か",L'k',L"掻",{L"書",L"描",L"か"});
            if (c.Object({L"鼻"}) && !Starts(r,L"かまれ") && !Has(before,{L"犬",L"猫",L"動物",L"人の"}))
                return propose(L"か",L'm',L"か",{L"噛",L"咬"});
            if (c.Object({L"オイル",L"エンジンオイル",L"冷却水",L"潤滑油",L"フィルター",L"部品",L"消耗品"}) &&
                !Has(after,{L"に変",L"に換"}))
                return propose(L"かえ",L'1',L"換え",{L"替え",L"変え",L"代え"});
            break;
        case L'は':
            if (c.Object({L"網",L"テント",L"ロープ",L"綱",L"幕",L"糸",L"監視の目",L"警戒網",L"包囲網"}))
                return propose(L"は",L'r',L"張",{L"貼"});
            if (c.Object({L"薬",L"粉",L"水量",L"分量",L"尿量",L"重さ",L"重量",L"質量",L"米",L"砂糖",L"小麦粉",L"材料"}))
                return propose(L"はか",L'r',L"量",{L"測",L"計",L"図"});
            if (c.Object({L"時間",L"経過時間",L"タイム",L"所要時間",L"脈の間隔",L"呼吸の間隔",L"陣痛の間隔",L"脈",L"秒数"}))
                return propose(L"はか",L'r',L"計",{L"測",L"量",L"図"});
            break;
        case L'う':
            if (c.Direction({L"鏡",L"手鏡",L"水面",L"鏡面",L"スクリーン",L"モニター",L"テレビ"}) &&
                !Has(before,{L"移動",L"データ",L"場所",L"切り替え"})) {
                if (Starts(r,L"うつし") || Starts(r,L"うつす") || Starts(r,L"うつさ"))
                    return propose(L"うつ",L's',L"映",{L"移",L"写"});
                return propose(L"うつ",L'r',L"映",{L"移",L"写"});
            }
            if (Has(before,{L"レントゲン",L"検診",L"写真",L"撮影",L"フィルム",L"カメラ"}) &&
                c.Subject({L"影",L"陰",L"顔",L"人影",L"姿",L"白い点",L"黒い点"}) &&
                !Has(before,{L"モニター",L"テレビ",L"画面",L"動画"}))
                return propose(L"うつ",L'r',L"写",{L"映",L"移"});
            if (c.Object({L"麺",L"うどん",L"そば",L"蕎麦",L"生地"}) &&
                !Has(before,{L"店で",L"売り場",L"ネット",L"価格",L"円で",L"販売"}) &&
                Has(before,{L"手作り",L"自家製",L"粉",L"こね",L"手で"}))
                return propose(L"う",L't',L"打",{L"売"});
            if (Has(before,{L"拳銃",L"ライフル",L"猟銃",L"銃弾",L"引き金",L"射撃",L"動くな"}) &&
                !Has(before,{L"販売",L"値段",L"金額",L"円で",L"売買"}))
                return propose(L"う",L't',L"撃",{L"打",L"う"});
            break;
        case L'も':
            if (c.Object({L"肩",L"首",L"腰",L"足",L"ふくらはぎ",L"背中",L"太もも",L"腕"}) &&
                !Has(before,{L"みんなの手",L"胴上げ"}))
                return propose(L"も",L'm',L"揉",{L"も",L"モ"});
            break;
        case L'あ':
            if (c.Object({L"店",L"家",L"席",L"部屋",L"店先",L"オフィス",L"職場",L"事務所"}) &&
                (Has(before,{L"出張",L"旅行",L"留守",L"しばらく",L"長く",L"不在",L"長期間"}) ||
                 Begins(after,{L"代わりに",L"留守",L"不在",L"期間中"})))
                return propose(L"あけ",L'1',L"空け",{L"開け"});
            if ((c.Subject({L"穴"}) && Has(before,{L"胃に",L"心に",L"胸に",L"ぽっかり"})) || Ends(c.raw,L"ぽっかり"))
                return propose(L"あ",L'k',L"空",{L"開"});
            if (c.Subject({L"意見",L"反論",L"疑問",L"不満の声",L"反対の声",L"候補",L"要望",L"批判の声"}) &&
                !Has(after,{L"価格",L"金額",L"値段"}))
                return propose(L"あが",L'r',L"挙が",{L"上が"});
            if (c.Object({L"実績",L"成果",L"勝利",L"例",L"具体例",L"功績",L"戦果",L"候補"}))
                return propose(L"あげ",L'1',L"挙げ",{L"上げ"});
            break;
        case L'た':
            if (c.Subject({L"建物",L"建屋",L"ビル",L"校舎",L"塀",L"マンション",L"住宅",L"旅館",L"ホテル",L"ブロック塀"}) &&
                Begins(r,{L"たって",L"たった",L"たち",L"たつ"}))
                return propose(L"た",L't',L"建",{L"立"});
            if (c.Object({L"空港",L"駅",L"ホテル",L"宿",L"旅館",L"港",L"日本",L"現地",L"故郷"}) &&
                !Begins(r,{L"たて",L"たたか",L"たの",L"たべ"}))
                return propose(L"た",L't',L"発",{L"立",L"建",L"断"});
            break;
        case L'き':
            if (c.Subject({L"値引き",L"割引",L"融通",L"小回り",L"応用",L"気転",L"つぶし",L"機転"}))
                return propose(L"き",L'k',L"利",{L"効",L"聞"});
            break;
        case L'し':
            if (c.Subject({L"ナット",L"ボルト",L"ねじ",L"ネジ",L"ベルト",L"キャップ",L"ひも",L"紐",L"バルブ"}) &&
                !Begins(r,{L"しまお",L"しまいま",L"しまわ"}))
                return propose(L"しま",L'r',L"締ま",{L"閉ま",L"しま"});
            break;
        case L'の':
            if (c.Object({L"手続き",L"例外",L"対象者",L"障害物",L"異物",L"ゴミ",L"ごみ",L"汚れ",L"原因",L"危険",L"不安",L"部分"}) &&
                !Has(before,{L"隙間",L"窓",L"穴",L"レンズ"}))
                return propose(L"のぞ",L'k',L"除",{L"のぞ",L"覗"});
            if ((c.Object({L"望遠鏡",L"顕微鏡",L"双眼鏡",L"カメラ",L"ファインダー",L"レンズ",L"隙間",L"すき間",L"穴"}) ||
                 EndsAny(c.raw,{L"穴から",L"隙間から",L"すき間から",L"窓から",L"物陰から"}) ||
                 (Has(before,{L"隙間から",L"物陰から",L"窓から"}) && c.Subject({L"顔",L"犬",L"猫",L"目"}))) &&
                 !Begins(r,{L"のぞきと",L"のぞきますと"}))
                return propose(L"のぞ",L'k',L"覗",{L"のぞ",L"除"});
            if (c.Direction({L"まな板",L"コンベア",L"台車",L"荷台",L"皿",L"お盆",L"天板",L"ベルトコンベア",L"パレット"}) &&
                !Has(before,{L"人を",L"子供を",L"子どもを",L"私を",L"猫を",L"犬を"})) {
                if (Starts(r,L"のせ") && Has(before,{L"荷物を",L"商品を",L"荷を",L"箱を",L"材料を",L"機材を",L"部品を",L"製品を",L"器材を",L"道具を",L"家具を",L"魚を",L"料理を",L"本を",L"書類を"}))
                    return propose(L"のせ",L'1',L"載せ",{L"乗せ"});
                if (Begins(after,{L"ままの",L"部品",L"荷物",L"製品",L"箱",L"材料",L"料理",L"商品"}) ||
                    Has(before,{L"荷物が",L"部品が",L"材料が",L"製品が",L"箱が",L"料理が",L"商品が"}))
                    return propose(L"の",L'r',L"載",{L"乗"});
            }
            break;
        }
        return {};
    }
};
#include "Grammar138.h"
