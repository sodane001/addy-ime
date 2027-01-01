#pragma once
#include "NumberPhrase.h"

// The reader has already identified and rendered the number. Resolve only
// homophonous counters, using the actual spellings of nearby nouns.
struct AddyCounter138 : AddyGrammar137 {
    static bool Possible(V text) {
        if (text.size()<2) return false;
        const size_t n = text.find_first_not_of(L"一二三四五六七八九十百千万");
        return n>0 && n<text.size() && V(L"回階件軒個戸時字周週台代棟等足速").find(text[n])!=V::npos;
    }

    // Take the head noun just before a particle or quantity adverb.
    static V Noun(V s) {
        for (int pass=0; pass<4; ++pass) {
            const auto n=s.size();
            for (V word : {L"合わせて",L"全部で",L"合わせ",L"合計",L"残り",L"あと",L"約",L"たった",
                           L"だけで",L"から",L"、",L"に",L"の",L"を",L"で",L"が",L"は",L"も"}) {
                if (!Ends(s,word)) continue;
                s.remove_suffix(word.size());
                break;
            }
            if (n==s.size()) break;
        }
        return s;
    }

    static wchar_t Choose(wchar_t unit, unsigned long long n, V l, V r) {
        const auto noun=Noun(l);
        switch (unit) {
        case L'回': case L'階':
            if (Begins(r,{L"戦",L"建",L"部分",L"席",L"の席",L"の客席"})) break;
            if (Starts(r,L"につき") && (r.size()==3 || V(L"一二三四五六七八九十百千万何、各１２３４５６７８９123456789").find(r[3])!=V::npos ||
                Begins(r,{L"につき平均",L"につき最大",L"につき最低",L"につき一律",L"につき上限",L"につき料金"})) &&
                !Has(l,{L"各階",L"各フロア",L"ビル"})) return L'回';
            if (Begins(r,{L"乗り換",L"乗り継",L"押し",L"押す",L"クリック",L"タップ",L"ノック",L"試し",L"読ん",
                L"読み直",L"測定",L"検査",L"繰り返",L"間違え",L"試み",L"見学",L"当て",L"外し"})) return L'回';
            if (EndsAny(noun,{L"回数",L"頻度"}) ||
                (EndsAny(l,{L"分間に",L"秒間に",L"時間に",L"時の",L"時半の",L"たった"}) &&
                 (r.empty() || Begins(r,{L"だ",L"です",L"しか",L"ある",L"に増",L"に減"}))) ||
                (EndsAny(l,{L"日で",L"年で",L"月で",L"週間で"}) && Begins(r,{L"に上っ",L"にのぼ",L"に達"}))) return L'回';
            if ((Ends(l,L"の") && EndsAny(noun,{L"役場",L"ビル",L"マンション",L"建物",L"校舎",L"会館",L"屋敷",
                    L"校内",L"病棟",L"研究棟",L"号棟",L"アパート",L"ホテル",L"旅館",L"スタンド",L"体育館"}) &&
                 (r.empty() || Begins(r,{L"の",L"に",L"で",L"だけ",L"から",L"へ",L"は",L"です",L"ほど"}))) ||
                Begins(r,{L"分の高さ",L"目の踊り場",L"の小部屋",L"の見晴らし",L"へ集合",L"に取り残さ"})) return L'階';
            if (!Has(l,{L"席",L"エレベーター",L"スタンド",L"観客",L"球場の",L"ビル",L"校舎"}) &&
                ((EndsAny(noun,{L"先発",L"投手",L"ピッチャー"}) && Begins(r,{L"で降り",L"を投げ",L"までは投げ"})) ||
                Has(r.substr(0,10),{L"ホームラン",L"無失点",L"奪三振",L"降板",L"好走塁",L"併殺",L"先制",L"加点",L"同点",L"満塁",L"本塁打",L"逆転",L"延長戦"}))) return L'回';
            if (EndsAny(l,{L"年に",L"月に",L"週に",L"時間に",L"分に",L"日に",L"年",L"月",L"週",L"回から"}) &&
                Begins(r,{L"も",L"以上",L"以下",L"だけ",L"から",L"まで",L"に増",L"に減",L"は"})) return L'回';
            if ((Begins(r,{L"以上",L"以下",L"より上",L"より下"}) && Has(l,{L"防犯",L"日当たり",L"部屋の階",L"階数"})) ||
                (Starts(r,L"分") && (EndsAny(noun,{L"階段",L"非常階段"}) || Begins(r,{L"分上り",L"分登",L"分昇",L"分上が"}))) ||
                Begins(r,{L"の部屋",L"のベランダ",L"の住人",L"の住民",L"の窓",L"に住",L"の天井",L"のバルコニー"})) return L'階';
            break;
        case L'件': case L'軒':
            // Houses affected by an incident and reports of the incident
            // have different counters. A direct object outranks a topic.
            if (Begins(r,{L"家",L"屋",L"茶屋",L"町",L"様",L"駅",L"村",L"市",L"丁目",L"公園",L"地区",L"交差点"})) break;
            if (EndsAny(noun,{L"問い合わせ",L"問合せ",L"相談",L"依頼",L"苦情",L"事故",L"報告",L"通報",L"通知",
                L"受注",L"注文",L"申し込み",L"申込み",L"電話",L"着信",L"メール",L"被害",L"予約",L"申請",L"応募",
                L"指摘",L"事例",L"コメント",L"レビュー",L"口コミ",L"取り引き",L"取引",L"物件",L"契約",L"案件",L"件数",
                L"不具合",L"意見",L"検索結果",L"検索",L"データ",L"登録",L"連絡",L"返事",L"反応",L"番号",L"記録",L"履歴"}) ||
                Begins(r,{L"の意見",L"の提案",L"の案が寄",L"送信",L"ヒット",L"受信",L"の報告",L"の問い合わせ",L"の電話",L"通報"}) ||
                (Ends(l,L"から") && Has(l,{L"連絡",L"通報",L"問い合わせ",L"依頼",L"苦情",L"報告",L"予約",L"注文"})) ||
                (Has(l,{L"検索",L"ヒット"}) && Begins(r,{L"以上",L"出",L"ヒット",L"表示"}))) return L'件';
            if (Begins(r,{L"焼け",L"が焼け",L"が全焼",L"が半焼",L"が倒壊",L"が全壊",L"が床上",L"が床下",
                L"が水に",L"が浸水",L"が流され",L"が建",L"建っ",L"はしご",L"ハシゴ"})) return L'軒';
            if (Begins(r,{L"が立ち退",L"が断水",L"が停電",L"の民家",L"の住宅",L"の集落",L"の農家",L"の飲食店",
                L"の店舗",L"続きの長屋",L"とも定休日",L"は内見"}) ||
                (Has(l,{L"断水",L"停電",L"浸水"}) && Begins(r,{L"に及",L"に上",L"にのぼ",L"に影響"})) ||
                (Has(l,{L"家庭訪問",L"訪問販売",L"往診",L"商店街",L"取引先",L"得意先",L"配達先",L"仕入れ先",L"訪問営業"}) &&
                 Begins(r,{L"回る",L"回っ",L"回り",L"回ら",L"を回",L"ずつ",L"に届け",L"につき",L"当た",L"あたり",L"当たり",
                           L"も回",L"も診",L"ほど",L"を訪",L"訪問"}))) return L'軒';
            if (EndsAny(l,{L"から",L"で",L"に"}) || Begins(r,{L"続",L"入",L"届",L"寄せ",L"受け",L"見つか",L"見つけ"})) break;
            if (EndsAny(noun,{L"店",L"店舗",L"薬局",L"居酒屋",L"飲み屋",L"本屋",L"魚屋",L"酒屋",L"パン屋",L"靴屋",
                L"コンビニ",L"スーパー",L"ドラッグストア",L"食堂",L"カフェ",L"銭湯",L"旅館",L"宿",L"ホテル",L"床屋",
                L"映画館",L"美容院",L"商店街",L"病院",L"民家",L"空き家",L"住宅",L"農家",L"小屋",L"アパート",L"長屋",
                L"窯元",L"集落",L"配達先"}) ||
                (Ends(noun,L"家") && !EndsAny(noun,{L"作家",L"画家",L"実家",L"国家",L"専門家",L"政治家",L"一家"}))) return L'軒';
            if (Starts(r,L"目") && EndsAny(l,{L"今年で",L"今月で",L"今週で",L"今月に入って",L"今年に入って"}) &&
                !Has(l,{L"店",L"家",L"訪問",L"居酒屋"})) return L'件';
            break;
        case L'週': case L'周':
            if (Begins(r,{L"続く",L"続い",L"にわた",L"に渡る"}) &&
                EndsAny(noun,{L"研修",L"放送",L"公演",L"講習",L"大会",L"試合",L"休み",L"雨",L"晴れ"})) return L'週';
            if (Begins(r,{L"間",L"年",L"忌",L"連続",L"続け",L"ぶり",L"おき"})) break;
            if (EndsAny(noun,{L"妊娠",L"入院",L"術後",L"検診",L"治療",L"リハビリ",L"研修",L"締め切り"}) ||
                (Ends(l,L"第") && Has(l,{L"ドラマ",L"放送",L"公開",L"連載"})) ||
                Begins(r,{L"で最終回",L"の放送",L"の番組"})) return L'週';
            if ((Ends(l,L"を") && EndsAny(noun,{L"コース",L"サーキット",L"校庭",L"トラック",L"グラウンド",L"運動場",L"湖",
                L"公園",L"池",L"地球",L"外周",L"周り",L"通路",L"廊下",L"湖畔",L"会場",L"島",L"競技場",L"市内",L"店内"})) ||
                (Begins(r,{L"目",L"ごと",L"毎"}) && (Has(l,{L"問題集",L"過去問",L"参考書",L"ゲーム",L"クリア",L"先頭の車",
                    L"マラソン",L"ランニング",L"走者",L"レース",L"読書",L"二周",L"一周"}) ||
                  Has(r,{L"ラップ",L"タイム",L"ピット",L"走行",L"首位",L"先頭",L"ゴール",L"周回",L"追い抜",L"追い越",
                    L"ギア",L"レベル",L"所持品",L"クリア",L"伏線",L"解き直",L"走り",L"通過時間"})))) return L'周';
            break;
        case L'時': case L'字':
            if (n>24 || Begins(r,{L"間",L"半",L"分",L"的",L"期",L"過ぎ",L"頃",L"ごろ",L"台",L"架",L"熟語"}) ||
                EndsAny(l,{L"午前",L"午後",L"朝",L"夜",L"深夜",L"夕方"})) break;
            if (Begins(r,{L"開始",L"開演",L"開場",L"終了",L"閉店",L"集合",L"出発",L"着",L"発",L"締切"})) return L'時';
            if (n==10 && (Begins(r,{L"に切り込",L"に切れ目",L"に縛",L"に裂",L"に補強",L"に紐",L"に交差"}) ||
                (Has(l,{L"底",L"口",L"傷",L"箱",L"紙",L"段ボール",L"シート",L"紐",L"ひも",L"帯",L"テープ",L"糸",L"切り",L"先"}) &&
                    Begins(r,{L"に縫",L"に折",L"に割",L"に貼",L"に張",L"にテープ",L"に重ね",L"に組",L"に結",L"に巻"})) ||
                (Has(l,{L"画面",L"中央",L"目印",L"中心"}) && Begins(r,{L"から目",L"に目",L"を見",L"を注視"})))) return L'字';
            if (EndsAny(noun,{L"字数",L"文字数",L"字数制限",L"字数の制限"}) ||
                Begins(r,{L"で答え",L"でまとめ",L"で要約",L"で説明",L"以内で",L"以内に",L"まで入力",L"書きなさ",L"ずつ書",L"ずつ読"}) ||
                (EndsAny(noun,{L"名前",L"氏名",L"見出し",L"一行",L"本文",L"文章",L"ひらがな",L"漢字",L"文字",L"要旨",L"内容",L"要約",L"理由"}) &&
                    Begins(r,{L"までに抑",L"までに収",L"までにおさ",L"以内",L"以下",L"ずつ",L"で書"}))) return L'字';
            break;
        case L'個': case L'戸':
            if (Begins(r,{L"建",L"目の駅",L"市",L"町",L"村",L"駅"})) break;
            if (EndsAny(noun,{L"電池",L"卵",L"ボール",L"団子",L"箱",L"りんご",L"ケーキ",L"漢字",L"部品",L"パン",L"ボタン",L"点",L"お菓子",L"個数"}) ||
                Begins(r,{L"書",L"焼い",L"食べ",L"飲ん"})) return L'個';
            if (EndsAny(noun,{L"戸数",L"軒数",L"住宅",L"民家",L"空き家",L"仮設住宅",L"アパート",L"マンション",L"農家",L"世帯数",L"団地",
                L"貸家",L"借家",L"分譲地",L"分譲住宅",L"床上浸水",L"床下浸水",L"全壊",L"半壊"}) ||
                Begins(r,{L"が床上",L"が床下",L"が全壊",L"が浸水",L"が水没",L"に水が",L"に給水",L"に送電",L"の民家",L"の住宅",
                    L"が停電",L"で停電",L"で断水",L"が断水",L"が倒壊",L"が全焼"}) ||
                (Has(l,{L"断水",L"停電",L"床上浸水",L"床下浸水"}) && !Ends(l,L"を") &&
                    Begins(r,{L"に影響",L"に上",L"に及",L"です",L"でした",L"以上",L"ほど"}))) return L'戸';
            break;
        case L'台': case L'代':
            if (n>=10 && n<=90 && n%10==0 &&
                ((EndsAny(noun,{L"運転手",L"運転者",L"男性",L"女性",L"年齢",L"年代",L"平均年齢",L"容疑者",L"被害者"}) &&
                  (r.empty() || Begins(r,{L"だ",L"です",L"前半",L"後半",L"半ば",L"以上",L"以下"}))) ||
                 (Begins(r,{L"の男性",L"の女性",L"の男女",L"の若者",L"の少年",L"の少女"}) &&
                  !Begins(r,{L"の男性用",L"の女性用"})))) return L'代';
            if (Begins(r,{L"前の機種",L"前の型",L"前のモデル"}) ||
                (Has(l,{L"歴代",L"当主",L"家業"}) && Begins(r,{L"分",L"続",L"にわた"}))) return L'代';
            if (Begins(r,{L"の男",L"の女",L"の人",L"の頃",L"男性",L"女性",L"前半",L"後半",L"半ば",L"以上の方"})) break;
            if (EndsAny(noun,{L"台数",L"駐車場",L"駐輪場",L"端末",L"自転車",L"自動車",L"血圧",L"脈拍",L"酸素濃度"}) ||
                Begins(r,{L"手配",L"駐車",L"駐輪",L"の機械",L"の車両",L"休車"}) ||
                (Has(l,{L"血圧",L"脈拍",L"脈が",L"酸素濃度"}) && Begins(r,{L"に下",L"に落",L"まで",L"に戻",L"で安定"}))) return L'台';
            break;
        case L'足': case L'速': {
            // A number followed by そく may count footwear, describe a gait
            // or name a transmission gear. Do not infer a gear from 走る alone.
            if (Begins(r,{L"度",L"力",L"達",L"報",L"読",L"攻",L"り",L"ら",L"す",L"し",L"せ",L"そう"})) break;
            if (Begins(r,{L"歩行",L"直立",L"のわらじ",L"の草鞋",L"で歩",L"で立",L"の靴"}) ||
                EndsAny(noun,{L"靴",L"靴下",L"スニーカー",L"シューズ",L"ブーツ",L"スリッパ",L"サンダル",
                              L"ソックス",L"パンプス",L"足袋",L"上履き",L"ローファー",L"下駄"})) return L'足';
            if (!n || n>32 || Has(l,{L"履い",L"履き",L"靴",L"裸足",L"足袋",L"ロボット",L"動物",L"歩行"})) break;
            if (Begins(r,{L"発進",L"で発進",L"から発進",L"のギア",L"のギヤ",L"ギア",L"ギヤ",
                L"にシフト",L"へシフト",L"に変速",L"へ変速",L"で加速",L"から加速",L"から減速",
                L"で回転数",L"だと回転数",L"のマニュアル車",L"でエンジン",L"でクラッチ"})) return L'速';
            if (EndsAny(noun,{L"ギア",L"ギヤ",L"変速機",L"変速器",L"シフト",L"シフトレバー",L"トランスミッション"}) &&
                (r.empty() || Begins(r,{L"に",L"へ",L"から",L"まで",L"で",L"の",L"です"}))) return L'速';
            if (EndsAny(noun,{L"坂道",L"上り坂",L"下り坂",L"急勾配",L"峠道"}) &&
                Begins(r,{L"で上る",L"で登る",L"で下る",L"で上が",L"で下り"})) return L'速';
            break;
        }
        case L'棟': case L'等':
            if (!Begins(r,{L"席",L"賞",L"級"}) && !EndsAny(noun,{L"群馬",L"印象",L"対象",L"現象"}) &&
                EndsAny(noun,{L"乳牛",L"子牛",L"競走馬",L"馬",L"羊",L"象",L"豚",L"パンダ",L"鯨",L"鹿"})) return L'頭';
            break;
        }
        return 0;
    }

    static V Sound(wchar_t unit) {
        switch (unit) {
        case L'回': case L'階': return L"かい";
        case L'件': case L'軒': return L"けん";
        case L'個': case L'戸': return L"こ";
        case L'時': case L'字': return L"じ";
        case L'週': case L'周': return L"しゅう";
        case L'台': case L'代': return L"だい";
        case L'棟': case L'等': case L'頭': return L"とう";
        case L'足': case L'速': return L"そく";
        default: return {};
        }
    }
    static bool Parsed(V reading,V digits,wchar_t unit,unsigned long long& value) {
        const V yomi=Sound(unit);
        if (yomi.empty()) return false;
        std::vector<AddyNum::detail::NumParse> forms;
        AddyNum::detail::ParseNumerals(reading,0,forms);
        for (const auto& p:forms) {
            if (Starts(reading.substr(p.end),yomi) && digits==AddyNum::detail::ToKanji(p.value,p.issen)) {
                value=p.value;
                return true;
            }
        }
        return false;
    }
    // 週に十件 and 週二十件 have the same reading. Verify both genuine
    // number forms and the counter, keeping this only as an alternative.
    static bool ParticleNi(V reading,V text) {
        if (text.size()<3 || !Starts(text,L"二十") || V(L"回階件軒個台").find(text[2])==V::npos ||
            !Starts(reading,L"にじ")) return false;
        unsigned long long value=0;
        return Parsed(reading,L"二十",text[2],value) && value==20 &&
               Parsed(reading.substr(1),L"十",text[2],value) && value==10;
    }
    // An explicit pin can be replayed without the surrounding sentence.
    // Still require the numeral, pronunciation and untouched suffix of a
    // real alternative. Never inject an arbitrary preferences-file value.
    static bool CanRestore(V reading,V text,V pinned) {
        if (text.size()!=pinned.size() || !Possible(text)) return false;
        if (pinned.front()==L'に' && text.substr(1)==pinned.substr(1)) return ParticleNi(reading,text);
        const auto pos=text.find_first_not_of(L"一二三四五六七八九十百千万");
        if (text[pos]==pinned[pos] || Sound(text[pos])!=Sound(pinned[pos]) ||
            text.substr(0,pos)!=pinned.substr(0,pos) || text.substr(pos+1)!=pinned.substr(pos+1)) return false;
        unsigned long long value=0;
        return Parsed(reading,text.substr(0,pos),text[pos],value);
    }
    static std::wstring Better(V reading, V text, V left, V right) {
        if (!Possible(text)) return {};
        const auto pos=text.find_first_not_of(L"一二三四五六七八九十百千万");
        const auto unit=text[pos];
        unsigned long long value=0;
        if (!Parsed(reading,text.substr(0,pos),unit,value)) return {};
        const auto end=std::wstring(text.substr(pos+1))+std::wstring(right.substr(0,16));
        auto l=Last(left,20);
        const auto cut=l.find_last_of(L"。！？!?");
        if (cut!=V::npos) l.remove_prefix(cut+1);
        const V r=V(end).substr(0,end.find_first_of(L"。！？!?"));
        const auto alt=Choose(unit,value,l,r);
        if (!alt || alt==unit) return {};
        auto word=std::wstring(text);
        word[pos]=alt;
        return word;
    }
};
