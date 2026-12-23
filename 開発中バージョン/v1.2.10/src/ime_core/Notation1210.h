#pragma once
// Addy IME v1.2.10 (ADDY_TUNE nota1210) - Kanji or Hiragana, and okurigana, by the type of word and the words around it.
//
// Runs after the notation passes of v1.2.4 - v1.2.9 (Convert 7.6 - 7.9b) on the #1 text of one clause. The spellings are
// those the expected texts of the tuning sets d2 - d11 write as their FIRST spelling (counted per reading and per
// neighbouring word); where the writers are split the pass does nothing. The rules are written for a kind of word or a
// grammatical position, not for a sentence:
//
//   1  A verb the statistical model reads as one all-Hiragana word, whose ordinary spelling is a compound or a Kanji that
//      covers three or more Kana (つみたてて -> 積み立てて, うかがわせて -> 伺わせて, ととのう -> 整う, いきわたる -> 行き渡る).
//      Such verbs have no homophones, so the model's cost gap decides (nota1210vg); verbs conventionally written in
//      Hiragana (いただく, はかどる, つまずく ...) are excluded.
//   2  Short verbs that are written in Kanji only next to certain words: ボールを|ける -> 蹴る, 一人で|でかける -> 出かける,
//      して|で|かける -> して出かける, <something that sounds>が + なる -> 鳴る, <a person>が + なくなる -> 亡くなる.
//   4  Nouns and sentence patterns: の + あと、-> 後、, 月の + はじめ -> 初め, の + よさ -> 良さ, ろうそくづくり -> 作り
//      (仕組みづくり, まちづくり stay), 役員ぎめ -> 決め, 昼どき -> 昼時, って + なんだろう -> 何だろう, 病院に + いけない ->
//      行けない, 〜くて + みていて -> 見ていて, が + おいてある -> 置いてある.
//   8  辞める without its object, in a sentence about work or lessons (有給を消化してから|やめる).
//  16  Okurigana: the standard full form (建て付け, 借り入れ, 繰り下げ, 泊まり, 行き先, 到着し次第), and the short forms
//      that are fixed terms (書留, 早割, 給与振込, 取扱説明書).
//  32  Kanji outside the jouyou table inside a word (味噌汁 -> みそ汁, 刺繍 -> 刺しゅう, 不揃い -> 不ぞろい) and jouyou Kanji
//      with a reading the table does not have (湖の辺 -> ほとり, 苗字 -> 名字, 灯す -> ともす, 看取る -> みとる).
//  64  Words and phrases the texts write in Hiragana: 確認の|上、-> うえ、, ほうが + 良さそう -> よさそう, 都合の + 良い ->
//      よい, 納得の + 行く -> いく, 受け入れを + 巡って -> めぐって, お返事 + 頂戴 -> ちょうだい, 羨ましい -> うらやましい.
// 256  The question か written as the suffix 化 (必要か、不要|化 -> か, いくら必要|化|心配だ -> か).
// 128  Rows of v1.2.4 - v1.2.8 that wrote in Hiragana what the texts write in Kanji: 捻挫, 畳む, 途切れ途切れ.
//
// Rewrite() returns true when it changed the text. It never sees user words, learned candidates or net words (the caller
// checks), and one word typed alone (no other clause, nothing before it) keeps the dictionary's spelling.

#include <climits>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>
#include "StatEngine.h"

namespace nota1210 {

struct Input {
    const std::wstring& reading;  // the clause
    const std::wstring& text;     // its #1 text
    const std::wstring& left;     // the sentence before the clause
    const std::wstring& prev;     // the text of the clause just before it (the end of `left`) ...
    const std::wstring& prevRd;   // ... and its reading ("" = unknown)
    const std::wstring& right;    // the sentence after the clause
    const std::wstring& rightRd;  // ... and its reading
    const MappedStatDict& dict;
    bool (*jouyou)(wchar_t);
    int bits;
    int verbGap;                  // bit 1: Kana cost - Kanji cost must be at least this
    int mixGap;                   // bit 32: a mixed spelling may cost this much more than the Kanji spelling
};

// One row: in the text, `from` (read `rd`; "" = `from` is all Kana) becomes `to` when one of `l` ends the text before it,
// none of `nl` does, one of `r` starts the text after it and none of `nr` does. Lists are separated by '|'; "" = no condition.
// Class letters in the lists: K a Kanji, T Katakana, N either, H Hiragana, O okurigana (a Kana after a Kanji),
// S a verbal noun (サ変, two or more Kanji; left lists only), ^ the start of a sentence or phrase, $ its end.
// ctx: one of these words must be somewhere in the sentence.
struct Row { int bit; const wchar_t* from; const wchar_t* rd; const wchar_t* to; const wchar_t* l; const wchar_t* nl; const wchar_t* r; const wchar_t* nr; const wchar_t* ctx = L""; };

// nouns after which 〜づくり stays Hiragana: what is made is not a thing
#define ADDY_N1210_ABSTRACT L"み|環境|まち|町|街|村|国|人|ひと|地域|職場|場|場所|体力|健康|体|からだ|身体|土|組織|チーム|関係|雰囲気|土台|基盤|基礎|きっかけ|仲間|友達|思い出|習慣|制度|体制|信頼|もの|モノ|物|社会|学校|学級|クラス|空間|時間|流れ|筋肉|筋力|脳|未来|ネットワーク|つながり|コミュニティ|コミュニティー|絆|土壌|機会|接点|リズム|ファン|家|顔|酒"
// places one goes round (巡る); everything else is argued about (めぐる)
#define ADDY_N1210_PLACE L"寺を|神社を|社を|地を|街を|町を|館を|泉を|島を|島々を|店を|城を|跡を|県を|園を|国を|々を|名所を|世界遺産を|文化遺産を|山を|海を|村を|都市を|カフェを|ショップを|スポットを|蔵を|庭を|湖を|滝を|駅を|宿を|美術を|世界を|四国を|京都を|奈良を|日本を|各地を|札所を|霊場を|建築を|温泉を|遺跡を|教会を|バーを|橋を|景勝地を|会場を|市場を|港を|公園を|観光地を|撮影地を|所を"

inline const std::vector<Row>& Rows() {
    static const std::vector<Row> rows = {
        // ---- 128: rows of the older passes, turned round
        {128, L"ねんざ", L"", L"捻挫", L"", L"", L"", L""},
        {128, L"とぎれとぎれ", L"", L"途切れ途切れ", L"", L"", L"", L""},
        // (洗濯物をたたむ stays: the older template texts write it so, and the tuning sets accept both)
        {128, L"たたん", L"", L"畳ん", L"", L"し|ま|は|洗濯物を|洗濯物", L"で|だ|どい|とい", L""},
        {128, L"たたむ", L"", L"畳む", L"", L"し|ま|洗濯物を|洗濯物", L"", L""},
        {128, L"たたみ", L"", L"畳み", L"", L"折り|し|ま|洗濯物を|洗濯物", L"方|かた|ます|まし|ませ|たい|たく|やす|にく|始|終|直|つつ", L""},
        {128, L"たため", L"", L"畳め", L"を|が|^|、|に|く|も|と|で", L"洗濯物を|洗濯物", L"ば|る|ない|なか|ます|まし|ませ", L""},
        {128, L"たたも", L"", L"畳も", L"を|が|^|、|に|く|も|と|で", L"洗濯物を|洗濯物", L"う", L""},
        {128, L"たたま", L"", L"畳ま", L"", L"い|し|ま|洗濯物を|洗濯物", L"な|ず|れ|せ", L""},

        // ---- 2: verbs
        {2, L"でかけ", L"", L"出かけ", L"て|まま|に|へ|と|を|は|も|が|、|^|ら|く|ず|り|か|今日|明日|昨日|週末|休日|朝|夜|曜|日|ば|から|こう|よう|で|し", L"あと|後|こと", L"た|て|る|ま|よ|ら|な|ず|る|先|前|際|ついで|つい|がけ|たい|たく|ちゃ|とく|直", L"直|なお"},
        {2, L"でかけ", L"", L"出かけ", L"お", L"", L"の|に|で|です|になる|、|$|日", L""},
        {2, L"ふりかけ", L"", L"振りかけ", L"を|に|く|と|、|^|て", L"", L"て|た|る|ます|まし|ませ|れ|なが|ない|なか|なさ|よう|ら|ず", L""},
        {2, L"はしれ", L"", L"走れ", L"", L"", L"な|ま|る|た|て|ば|そ|ず", L""},
        {2, L"しく", L"", L"敷く", L"を", L"", L"", L"じ|み"},
        {2, L"しから", L"", L"叱ら", L"に|は|も|、|^|て|が|で|く", L"", L"れ", L""},
        {2, L"しかっ", L"", L"叱っ", L"を|、|^", L"", L"て|た|ち", L""},
        {2, L"しかり", L"", L"叱り", L"を|、|^|に|て|く|も", L"", L"すぎ|過ぎ|つけ|ま|なが|たい|たく|方", L""},
        {2, L"しかる", L"", L"叱る", L"を|、|^|に|て|く", L"", L"と|の|こ|よ|時|とき|前|、|$|人|親|側|方|ほう", L"べ|のち|後"},
        {2, L"けっ", L"", L"蹴っ", L"を", L"", L"た|て|ち", L""},
        {2, L"ける", L"", L"蹴る", L"を", L"", L"", L""},
        {2, L"けり", L"", L"蹴り", L"を", L"", L"ま|、|な|た|上|飛|返|つ|に|損|そこ", L""},
        {2, L"けら", L"", L"蹴ら", L"を|に", L"", L"れ", L""},
        {2, L"けろ", L"", L"蹴ろ", L"を", L"", L"う", L""},
        {2, L"たそう", L"", L"足そう", L"を|か|少し|もう|あと", L"", L"", L""},
        {2, L"たし", L"", L"足し", L"を", L"", L"て|た|ま|なが|ち", L""},
        {2, L"たす", L"", L"足す", L"を", L"", L"", L"き|け|か|う"},
        {2, L"で", L"", L"出", L"を", L"", L"た|て|る|よう|ます|まし|ませ|ない|なけ|なく|れば|られ", L""},
        {2, L"であっ", L"", L"出会っ", L"と|に", L"", L"た|て", L""},
        {2, L"であい", L"", L"出会い", L"と|に", L"", L"まし|ます|ませ|が|を|は", L""},
        {2, L"つい", L"", L"突い", L"ミスを|隙を|すきを|弱点を|核心を|裏を|意表を|盲点を|図星を|虚を", L"", L"た|て", L""},
        {2, L"つき", L"", L"突き", L"ミスを|隙を|すきを|弱点を|核心を|裏を|意表を|盲点を|図星を|虚を", L"", L"、|ま|な|た", L""},
        {2, L"つく", L"", L"突く", L"ミスを|隙を|すきを|弱点を|核心を|裏を|意表を|盲点を|図星を|虚を", L"", L"", L""},
        {2, L"なく", L"", L"泣く", L"がって|しくしく|めそめそ|えんえん|ぎゃんぎゃん", L"", L"$|の|こ|よ|か|と|子|だ|声", L""},
        {2, L"ねなさい", L"", L"寝なさい", L"に|は|^|、|く|で|も|う|と|ら", L"", L"", L""},
        {2, L"よいそう", L"", L"酔いそう", L"て|に|で|^|、", L"", L"に", L""},
        {2, L"いた", L"", L"痛", L"すぎて|過ぎて", L"", L"い|く|か", L""},
        {2, L"おい", L"", L"置い", L"分|時間|晩|秒", L"", L"て|た", L"ては|ても"},
        {2, L"はいる", L"", L"入る", L"が|たくさん|いっぱい|風呂", L"", L"", L""},
        {2, L"はいっ", L"", L"入っ", L"が|たくさん|いっぱい|風呂", L"", L"て|た", L""},
        {2, L"はいら", L"", L"入ら", L"が|たくさん|いっぱい|風呂", L"", L"な|ず", L""},
        {2, L"かって", L"", L"買って", L"何か|なにか|T|お菓子|花|服|靴|肉|魚|牛乳|弁当|飲み物|お土産", L"ペット|チーム|レース", L"帰|かえ|いこ|いく|いき|くる|きて|きた|きま|こよ|おい|おく|おこ|あげ|もら|くれ", L""},
        {2, L"あっ", L"", L"会っ", L"ばったり", L"", L"た|て", L""},
        {2, L"あう", L"", L"会う", L"ばったり", L"", L"", L""},
        {2, L"あい", L"", L"会い", L"ばったり", L"", L"ま", L""},
        {2, L"たり", L"", L"足り", L"人|個|枚|円|本|分|つ|冊|点|万|千", L"", L"な|ま|る|そ", L"なが"},
        {2, L"つけ", L"", L"漬け", L"一晩|ひと晩|一昼夜", L"", L"て|る|た|込|こ", L""},
        {2, L"かけ", L"", L"書け", L"^|、|全然|半分も|まだ|一行も|一文字も|もう|やっと|うまく|なかなか|は|が|も", L"", L"て|な|ま|た|る", L"", L"感想文|レポート|論文|作文|原稿|手紙|日記|記事|小説|文章|報告書|履歴書|エッセイ|志望動機"},
        {2, L"みた", L"", L"見た", L"ドラマをまとめて|アニメをまとめて|動画をまとめて|映画をまとめて|番組をまとめて|録画をまとめて|シリーズをまとめて|全話まとめて|全話を通して|録画しておいて", L"", L"", L""},
        {2, L"みる", L"", L"見る", L"ドラマをまとめて|アニメをまとめて|動画をまとめて|映画をまとめて|番組をまとめて|録画をまとめて|シリーズをまとめて|全話まとめて|全話を通して|録画しておいて", L"", L"", L""},
        {2, L"ひきつけ", L"", L"引きつけ", L"を|に|く", L"", L"る|て|た|ら|ま|な", L""},
        {2, L"ほうって", L"", L"放って", L"", L"", L"お|は|く|も", L""},
        {2, L"かたまり", L"", L"固まり", L"", L"", L"始|はじめ|かけ|やす|にく|ます|まし|ませ|つつ|出|だし", L""},
        {2, L"わすれ", L"", L"忘れ", L"", L"", L"た|て|る|な|ま|物|も|防", L"なぐ|な草"},
        {2, L"そこね", L"", L"損ね", L"O", L"", L"た|て|る|な|ま", L""},
        {2, L"そこなっ", L"", L"損なっ", L"O", L"", L"た|て", L""},
        {2, L"はじめ", L"", L"始め", L"O", L"", L"た|て|る|ま|よ|な|ら|ば", L""},
        {2, L"おわっ", L"", L"終わっ", L"O", L"", L"た|て", L""},
        {2, L"おわる", L"", L"終わる", L"O", L"", L"", L""},
        {2, L"つづけ", L"", L"続け", L"O", L"", L"た|て|る|ま|よ|な|ら", L""},
        {2, L"なおし", L"", L"直し", L"O", L"", L"た|て|ま|、|$|を|が|は|の|な", L""},
        {2, L"なおす", L"", L"直す", L"O", L"", L"", L""},
        {2, L"なおそ", L"", L"直そ", L"O", L"", L"う", L""},
        {2, L"あっ", L"", L"合っ", L"笑い|話し|助け|出し|掛け|かけ|付き|落ち|愛し|支え|教え|知り|譲り|褒め|ほめ|競い|争い|見せ|分け|励まし|認め|高め|絡み|重なり|引き|押し|殴り|言い|向き|噛み|混じり|混ざり|溶け|響き|釣り|似|抱き|寄り|隣り|協力し|補い|語り", L"", L"た|て|ち", L""},
        {2, L"あい", L"", L"合い", L"笑い|話し|助け|出し|掛け|落ち|愛し|支え|教え|譲り|褒め|ほめ|競い|分け|励まし|認め|高め|重なり|殴り|噛み|補い|語り", L"", L"ま|た|な|、|$|の|を|が|に|は|で", L"だ"},
        {2, L"あう", L"", L"合う", L"笑い|話し|助け|出し|掛け|かけ|落ち|愛し|支え|教え|譲り|褒め|ほめ|競い|分け|励まし|認め|高め|重なり|殴り|噛み|補い|語り|向き", L"", L"", L"ん"},
        {2, L"あお", L"", L"合お", L"笑い|話し|助け|出し|掛け|かけ|落ち|支え|教え|譲り|褒め|ほめ|競い|分け|励まし|認め|高め|補い|語り|向き", L"", L"う", L""},
        {2, L"あえ", L"", L"合え", L"笑い|話し|助け|出し|掛け|かけ|落ち|支え|教え|譲り|分け|励まし|認め|高め|補い|語り|向き", L"", L"る|ば|た|ま|な", L""},
        {2, L"き", L"", L"利", L"小回りが|融通が|機転が|無理が|鼻が|見通しが|歯止めが|潰しが|つぶしが|抑えが|押さえが", L"", L"く|か|い|き", L""},

        // ---- 4: nouns and patterns
        {4, L"あと", L"", L"後", L"の", L"傷の|やけどの|火傷の|刺されの|ニキビの|にきびの|日焼けの|涙の|足の|タイヤの|シミの|汗の", L"、|$", L""},
        {4, L"あと", L"", L"後", L"前と|前や|前か|前も", L"", L"に|の|で|を|は|が|も|、|$", L""},
        {4, L"はじめ", L"", L"初め", L"の|月", L"もの", L"に|は|の|から|まで|ごろ|ころ|頃|、|$|だ|で|と|が|を", L"の一|にして|として|とする"},
        {4, L"始め", L"はじめ", L"初め", L"月|月の|年の|週の|世紀の|時代の|春の|夏の|秋の|冬の|学期の", L"", L"に|は|の|から|まで|ごろ|ころ|頃|、|$|だ|で|と|が", L""},
        {4, L"よさ", L"", L"良さ", L"の", L"", L"", L"そ|げ|こ|ん"},
        {4, L"づくり", L"", L"作り", L"", L"て|に|荷|若|造|" ADDY_N1210_ABSTRACT, L"", L""},
        {4, L"手づくり", L"てづくり", L"手作り", L"", L"", L"", L""},
        {4, L"ぎめ", L"", L"決め", L"N", L"月|人", L"", L""},
        {4, L"どき", L"", L"時", L"N|O", L"今|と|時|ドキ|頃|何", L"", L"どき|ド|り|っ|ま|き"},
        {4, L"作りおき", L"つくりおき", L"作り置き", L"", L"", L"", L""},
        {4, L"取りおき", L"とりおき", L"取り置き", L"", L"", L"", L""},
        {4, L"買いおき", L"かいおき", L"買い置き", L"", L"", L"", L""},
        {4, L"おいて", L"", L"置いて", L"が|は|も|を|と|N", L"", L"ある|あっ|あり|ない|なか|なく", L""},
        {4, L"おいて", L"", L"置いて", L"に", L"", L"帰|かえ|きた|きて|きま|くだ|おく|おい|おき|もら|あった|あり|ある$|ある、|あるの|あるよ|あるけ|あるか|あるが|あるは|あるから|ない|なか", L""},
        {4, L"みて", L"", L"見て", L"くて", L"", L"", L""},
        {4, L"みてしま", L"", L"見てしま", L"て|で|い|、|^|を|が|は|も|に|K", L"", L"", L""},
        {4, L"まったく", L"", L"全く", L"", L"", L"", L"、|$|だ|ね|もう|もっ"},
        {4, L"なんだ", L"", L"何だ", L"って|は|とは|これ|それ|あれ", L"", L"ろう|ろ、|ろ$|っけ|った", L""},
        {4, L"なんです", L"", L"何です", L"って|は|とは|これ|それ|あれ", L"", L"か", L""},
        {4, L"なんなの", L"", L"何なの", L"って|は|とは|これ|それ|あれ", L"", L"", L""},
        {4, L"なんの", L"", L"何の", L"", L"の|い|な|た|る|だ|ん", L"", L"その|こと|、"},
        {4, L"なんでも", L"", L"何でも", L"", L"いくら|ん", L"", L""},
        {4, L"いけな", L"", L"行けな", L"に|へ|にも|へも|には|へは|Nから|ここから|そこから|まで|Nで|今日は|明日は|日は|週は|末は|曜は|午後は|午前は|今年は|来年は|年は|月は|会は|会には|今日も|明日も|今年も|来週も|今週も", L"ては|では|とは|てに|ままで|絶対に|非常に|うに", L"い|く|か|さ", L""},
        {4, L"いけなく", L"", L"行けなく", L"", L"て|んで|いで|とは|ては|では|く|に|ず|も|ば|と|ちゃ|きゃ|じゃ|ら|は", L"て|な", L""},
        {4, L"片づ", L"かたづ", L"片付", L"", L"", L"け|い|く|か|き", L""},
        {4, L"め", L"", L"目", L"狙い|変わり|分かれ|切れ|折り|結び|割れ|裂け|縫い|落ち|効き|焦げ|境|継ぎ|合わせ|つなぎ|見た|役|織り|編み", L"", L"の|が|を|に|は|で|だ|と|、|$|も", L"だか|でた|がね"},
        {4, L"ゆうぎ", L"", L"遊戯", L"お|^", L"", L"会|室|を|で", L""},
        {4, L"うちがま", L"", L"内釜", L"", L"", L"", L""},
        {4, L"おはなし会", L"おはなしかい", L"お話会", L"", L"", L"", L""},
        {4, L"つまり", L"", L"詰まり", L"の|鼻|便|目|血管", L"とどの", L"で|は|が|を|も|に|や|の", L""},
        {4, L"たび", L"", L"旅", L"る|い|の|た|な|^|、", L"この|その|あの|たび|度", L"は|が|を|で|に出た|に出る|に出よ|に出て|にでた|にでる|にでよ|にでて", L"をは|を履"},
        {4, L"おり", L"", L"折", L"しき|しい|い|の|な", L"", L"、", L""},
        {4, L"かかり", L"", L"係", L"^|、|の", L"", L"まで|の者|の方|の人|員", L""},
        {4, L"こころ", L"", L"心", L"の|^|、|が|は|を|い|な|た|に|と", L"漱石の", L"の|が|を|に|から|も|は|、|で|と", L"がけ|がま|がわ|がら|をこめ"},
        {4, L"からに", L"", L"空に", L"が|は|も|を|度|ほとんど", L"", L"なっ|なり|なる|なら|した|して|しよ|しま|する", L""},
        {4, L"からだった", L"", L"空だった", L"が|は|も", L"", L"", L""},
        {4, L"なんかに", L"", L"何科に", L"^|、|は|ら|で|も", L"", L"行けば|行った|行く|行き|いけば|いった|いく|かかれば|かかっ|相談", L""},
        {4, L"なに", L"", L"何", L"^|、|って|は|に|で|も|が|と|の", L"", L"K|たべ|して|しよ|する|した|が|を|か|も", L"なに"},
        {4, L"くもん", L"", L"公文", L"の|^|、|は|も", L"", L"の|に|式|を|教|は|、|で", L""},
        {4, L"見守りたい", L"みまもりたい", L"見守り隊", L"", L"", L"のK|の方|の人|に入|に参|として|が|は|、", L""},
        {4, L"か", L"", L"化", L"アニメ|映画|ドラマ|ゲーム|書籍|商品|実写|舞台|コミック|グッズ|製品", L"", L"決|が決|し|する|した|され|権|作品|希望", L""},
        {4, L"さくら", L"", L"桜", L"", L"", L"満開|並木|前線|吹雪", L""},
        {4, L"おかわり", L"", L"お変わり", L"", L"", L"ありま|ござい|なく|ないで", L""},
        {4, L"そこ", L"", L"底", L"Kの|Tの", L"私の|僕の|俺の|彼の|彼女の|人の|君の|今の|次の|前の|者の|誰の|他の|別の", L"で|に|から|まで|を|、|も|は|が見|が抜|が深|が浅", L""},
        {4, L"そこ", L"", L"底", L"澄んでいて、|澄んで|透き通って|透き通っていて、|透明で、", L"", L"まで|が|の|に", L""},
        {4, L"殻に", L"からに", L"空に", L"が|は|も", L"", L"なっ|なり|なる|なら|した|して|しよ|しま|する", L""},
        {4, L"床や", L"とこや", L"床屋", L"", L"", L"に|で|さん|へ|の|は|を|が", L""},

        // ---- 16: okurigana, the full forms
        {16, L"建付け", L"たてつけ", L"建て付け", L"", L"", L"", L""},
        {16, L"借入", L"かりいれ", L"借り入れ", L"", L"", L"の|を|が|は|に|も|で|、|$|し|と|す|さ|や", L""},
        {16, L"繰上げ", L"くりあげ", L"繰り上げ", L"", L"", L"", L"K"},
        {16, L"繰下げ", L"くりさげ", L"繰り下げ", L"", L"", L"", L"K"},
        {16, L"繰越し", L"くりこし", L"繰り越し", L"", L"", L"", L"K"},
        {16, L"振込み", L"ふりこみ", L"振り込み", L"", L"", L"", L"K"},
        {16, L"申込み", L"もうしこみ", L"申し込み", L"", L"", L"", L""},
        {16, L"払込み", L"はらいこみ", L"払い込み", L"", L"", L"", L"K"},
        {16, L"取扱い", L"とりあつかい", L"取り扱い", L"", L"", L"", L"K"},
        {16, L"受取り", L"うけとり", L"受け取り", L"", L"", L"", L"K"},
        {16, L"組合せ", L"くみあわせ", L"組み合わせ", L"", L"", L"", L""},
        {16, L"打合せ", L"うちあわせ", L"打ち合わせ", L"", L"", L"", L""},
        {16, L"問合せ", L"といあわせ", L"問い合わせ", L"", L"", L"", L""},
        {16, L"待合せ", L"まちあわせ", L"待ち合わせ", L"", L"", L"", L""},
        {16, L"引越し", L"ひっこし", L"引っ越し", L"", L"", L"", L""},
        {16, L"売切れ", L"うりきれ", L"売り切れ", L"", L"", L"", L""},
        {16, L"取消し", L"とりけし", L"取り消し", L"", L"", L"", L""},
        {16, L"書込み", L"かきこみ", L"書き込み", L"", L"", L"", L""},
        {16, L"貸出し", L"かしだし", L"貸し出し", L"", L"", L"", L""},
        {16, L"乗換え", L"のりかえ", L"乗り換え", L"", L"", L"", L""},
        {16, L"切替え", L"きりかえ", L"切り替え", L"", L"", L"", L""},
        {16, L"入替え", L"いれかえ", L"入れ替え", L"", L"", L"", L""},
        {16, L"立替え", L"たてかえ", L"立て替え", L"", L"", L"", L""},
        {16, L"積立て", L"つみたて", L"積み立て", L"", L"", L"", L"K"},
        {16, L"泊り", L"とまり", L"泊まり", L"", L"", L"", L""},
        {16, L"買食い", L"かいぐい", L"買い食い", L"", L"", L"", L""},
        {16, L"行先", L"いきさき", L"行き先", L"", L"", L"", L""},
        {16, L"行先", L"ゆきさき", L"行き先", L"", L"", L"", L""},
        {16, L"住心地", L"すみごこち", L"住み心地", L"", L"", L"", L""},
        {16, L"勝点", L"かちてん", L"勝ち点", L"", L"", L"", L""},
        {16, L"立入検査", L"たちいりけんさ", L"立ち入り検査", L"", L"", L"", L""},
        {16, L"申込期", L"もうしこみき", L"申し込み期", L"", L"", L"間|限|日", L""},
        {16, L"申込締", L"もうしこみし", L"申し込み締", L"", L"", L"", L""},
        {16, L"申込方法", L"もうしこみほうほう", L"申し込み方法", L"", L"", L"", L""},
        {16, L"申込開始", L"もうしこみかいし", L"申し込み開始", L"", L"", L"", L""},
        {16, L"回払", L"かいばらい", L"回払い", L"", L"", L"の|に|で|を|が|は|も|、|$|と|だ|か|し", L""},
        {16, L"月付", L"がつづけ", L"月付け", L"", L"", L"の|で|に|、|$", L""},
        {16, L"日付", L"にちづけ", L"日付け", L"", L"", L"の|で|に|、|$", L""},
        {16, L"落し", L"おとし", L"落とし", L"", L"", L"", L""},
        {16, L"出来次第", L"できしだい", L"でき次第", L"", L"", L"", L""},
        {16, L"あり方", L"ありかた", L"在り方", L"の", L"", L"を|が|に|は|も|、|$|と|で", L""},
        {16, L"隣り", L"となり", L"隣", L"", L"", L"", L"合|あ"},
        {16, L"話し", L"はなし", L"話", L"の|い|な|た|る", L"お|ての|での", L"を|が|も|、|だと|では|$|にな|によ", L""},
        {16, L"夜ふかし", L"よふかし", L"夜更かし", L"", L"", L"", L""},
        {16, L"大振り", L"おおぶり", L"大ぶり", L"", L"", L"", L""},
        {16, L"小振り", L"こぶり", L"小ぶり", L"", L"", L"", L""},
        {16, L"心あたり", L"こころあたり", L"心当たり", L"", L"", L"", L""},
        {16, L"返点", L"かえりてん", L"返り点", L"", L"", L"", L""},
        {16, L"冷ご飯", L"ひやごはん", L"冷やご飯", L"", L"", L"", L""},
        {16, L"揚げだし", L"あげだし", L"揚げ出し", L"", L"", L"", L""},
        {16, L"たちばなし", L"", L"立ち話", L"", L"", L"", L""},
        {16, L"たち話", L"たちばなし", L"立ち話", L"", L"", L"", L""},
        {16, L"晴", L"はれ", L"晴れ", L"", L"", L"ときどき|時々|のち|一時|後|$|、|で|だ|の|が|か|と|は|も", L"れ"},
        {16, L"曇", L"くもり", L"曇り", L"", L"", L"ときどき|時々|のち|一時|後|$|、|で|だ|に|の|が|か|と|は|も", L"り"},
        {16, L"積立", L"つみたて", L"積み立て", L"", L"", L"に回|をし|を始|を増|を減|を続|をや|して|した|する", L"N"},
        {16, L"ナガ時間", L"ながじかん", L"長時間", L"", L"", L"", L""},
        // ... the fixed short forms
        {16, L"書き留め", L"かきとめ", L"書留", L"", L"", L"で|郵便|にし|料|の", L"てお|ておく"},
        {16, L"早割り", L"はやわり", L"早割", L"", L"", L"", L""},
        {16, L"振り込み人", L"ふりこみにん", L"振込人", L"", L"", L"", L""},
        {16, L"振り込み先", L"ふりこみさき", L"振込先", L"", L"", L"", L""},
        {16, L"給与振り込み", L"きゅうよふりこみ", L"給与振込", L"", L"", L"", L""},
        {16, L"振り込み", L"ふりこみ", L"振込", L"給与|総合|口座|銀行|賃金|年金|報酬", L"", L"の|を|が|は|に|で|、|$|と|も", L""},
        {16, L"受け取り人", L"うけとりにん", L"受取人", L"", L"", L"", L""},
        {16, L"取り扱い説明書", L"とりあつかいせつめいしょ", L"取扱説明書", L"", L"", L"", L""},
        {16, L"組み戻し", L"くみもどし", L"組戻し", L"", L"", L"", L""},
        {16, L"請け書", L"うけしょ", L"請書", L"", L"", L"", L""},

        // ---- 32: Kanji outside the table that have no spelling of their own in the model, or another jouyou Kanji
        {32, L"有耶無耶", L"うやむや", L"うやむや", L"", L"", L"", L""},
        {32, L"贅沢", L"ぜいたく", L"ぜいたく", L"", L"", L"", L""},
        {32, L"雛様", L"ひなさま", L"ひな様", L"", L"", L"", L""},
        {32, L"雛形", L"ひながた", L"ひな形", L"", L"", L"", L""},
        {32, L"雛型", L"ひながた", L"ひな型", L"", L"", L"", L""},
        {32, L"空焚き", L"からだき", L"空だき", L"", L"", L"", L""},
        {32, L"凧揚げ", L"たこあげ", L"たこ揚げ", L"", L"", L"", L""},
        {32, L"凧上げ", L"たこあげ", L"たこ揚げ", L"", L"", L"", L""},
        {32, L"凧あげ", L"たこあげ", L"たこ揚げ", L"", L"", L"", L""},
        {32, L"湯呑み", L"ゆのみ", L"湯飲み", L"", L"", L"", L""},
        {32, L"湯呑", L"ゆのみ", L"湯飲み", L"", L"", L"", L"み"},
        {32, L"御鞭撻", L"ごべんたつ", L"ご鞭撻", L"", L"", L"", L""},
        {32, L"石けん", L"せっけん", L"せっけん", L"", L"", L"", L""},
        {32, L"苗字", L"みょうじ", L"名字", L"", L"", L"", L""},
        {32, L"慶び", L"よろこび", L"喜び", L"お", L"", L"", L""},
        {32, L"脇芽", L"わきめ", L"わき芽", L"", L"", L"", L""},
        {32, L"灰汁", L"あく", L"あく", L"", L"", L"", L""},
        // ... jouyou Kanji, the reading is not in the table
        {32, L"挫", L"くじ", L"くじ", L"", L"", L"い|く|き|け", L""},
        {32, L"和え", L"あえ", L"あえ", L"", L"", L"", L""},
        {32, L"避け", L"よけ", L"よけ", L"", L"", L"", L""},
        {32, L"留", L"とど", L"とど", L"", L"", L"め|ま", L""},
        {32, L"止", L"とど", L"とど", L"", L"", L"め|ま", L""},
        {32, L"括", L"くく", L"くく", L"", L"", L"", L""},
        {32, L"辺", L"ほとり", L"ほとり", L"", L"", L"", L""},
        {32, L"住処", L"すみか", L"すみか", L"", L"", L"", L""},
        {32, L"住み処", L"すみか", L"すみか", L"", L"", L"", L""},
        {32, L"甲", L"かぶと", L"かぶと", L"", L"", L"", L""},
        {32, L"腸", L"はらわた", L"はらわた", L"", L"", L"", L""},
        {32, L"番", L"つがい", L"つがい", L"", L"蝶", L"", L""},
        {32, L"刷毛", L"はけ", L"はけ", L"", L"", L"", L""},
        {32, L"氷柱", L"つらら", L"つらら", L"", L"", L"", L""},
        {32, L"旨味", L"うまみ", L"うまみ", L"", L"", L"", L""},
        {32, L"浸か", L"つか", L"つか", L"", L"", L"", L""},
        {32, L"被", L"かぶ", L"かぶ", L"", L"", L"り|っ|る|ら|れ|ろ|せ|さ", L""},
        {32, L"灯", L"とも", L"とも", L"", L"", L"す|し|る|っ|り|さ|そ", L""},
        {32, L"点", L"とも", L"とも", L"", L"", L"す|し|る|っ|り|さ|そ", L""},
        {32, L"解", L"ほぐ", L"ほぐ", L"", L"", L"", L""},
        {32, L"解", L"ほど", L"ほど", L"", L"", L"い|く|け|き|こ", L""},
        {32, L"解", L"ほつ", L"ほつ", L"", L"", L"れ", L""},
        {32, L"止", L"や", L"や", L"", L"", L"む|ん|ま|み|め|も", L""},
        {32, L"退", L"ど", L"ど", L"", L"", L"い|く|け|か|き", L""},
        {32, L"退", L"の", L"の", L"", L"", L"い|く|け|か|き", L""},
        {32, L"拘", L"こだわ", L"こだわ", L"", L"", L"", L""},
        {32, L"拘", L"かかわ", L"かかわ", L"", L"", L"", L""},
        {32, L"囚", L"とら", L"とら", L"", L"", L"わ", L""},
        {32, L"強請", L"ねだ", L"ねだ", L"", L"", L"", L""},
        {32, L"強張", L"こわば", L"こわば", L"", L"", L"", L""},
        {32, L"凹", L"へこ", L"へこ", L"", L"", L"", L""},
        {32, L"凹", L"くぼ", L"くぼ", L"", L"", L"", L""},
        {32, L"捻", L"ひね", L"ひね", L"", L"", L"", L""},
        {32, L"弾", L"はじ", L"はじ", L"", L"", L"く|い|き|か|け", L""},
        {32, L"微笑", L"ほほえ", L"ほほえ", L"", L"", L"", L""},
        {32, L"看取", L"みと", L"みと", L"", L"", L"り|る|っ|ら", L""},
        {32, L"護", L"まも", L"守", L"", L"", L"", L""},
        {32, L"温", L"ぬる", L"ぬる", L"", L"", L"い|く|め|か|ま", L""},
        {32, L"怠", L"だる", L"だる", L"", L"", L"", L""},
        {32, L"煩", L"うるさ", L"うるさ", L"", L"", L"", L""},
        {32, L"可笑", L"おか", L"おか", L"", L"", L"し", L""},
        {32, L"不味", L"まず", L"まず", L"", L"", L"", L""},
        {32, L"虚", L"むな", L"むな", L"", L"", L"し", L""},
        {32, L"空", L"むな", L"むな", L"", L"", L"し", L""},
        {32, L"虚", L"うつ", L"うつ", L"", L"", L"ろ", L""},
        {32, L"容易", L"たやす", L"たやす", L"", L"", L"い|く", L""},
        {32, L"相応", L"ふさわ", L"ふさわ", L"", L"", L"し", L""},
        {32, L"労", L"いたわ", L"いたわ", L"", L"", L"", L""},
        {32, L"労", L"ねぎら", L"ねぎら", L"", L"", L"", L""},
        {32, L"弄", L"いじ", L"いじ", L"", L"", L"", L""},
        {32, L"企", L"たくら", L"たくら", L"", L"", L"", L""},
        {32, L"抗", L"あらが", L"あらが", L"", L"", L"", L""},
        {32, L"堪", L"こら", L"こら", L"", L"", L"", L""},
        {32, L"屈", L"かが", L"かが", L"", L"", L"", L""},
        {32, L"匿", L"かくま", L"かくま", L"", L"", L"", L""},
        {32, L"傾げ", L"かしげ", L"かしげ", L"", L"", L"", L""},
        {32, L"傍", L"そば", L"そば", L"", L"", L"", L""},
        {32, L"側", L"そば", L"そば", L"", L"", L"", L""},
        {32, L"刺", L"とげ", L"とげ", L"", L"", L"", L""},
        {32, L"流石", L"さすが", L"さすが", L"", L"", L"", L""},
        {32, L"暫", L"しばら", L"しばら", L"", L"", L"く", L""},
        {32, L"予", L"あらかじ", L"あらかじ", L"", L"", L"め", L""},
        {32, L"略", L"ほぼ", L"ほぼ", L"", L"", L"", L""},
        {32, L"凡", L"おおよ", L"おおよ", L"", L"", L"そ", L""},
        {32, L"凡", L"およ", L"およ", L"", L"", L"そ", L""},
        {32, L"凡", L"すべ", L"すべ", L"", L"", L"て", L""},
        {32, L"因", L"ちな", L"ちな", L"", L"", L"み|ん", L""},
        {32, L"悪戯", L"いたずら", L"いたずら", L"", L"", L"", L""},
        {32, L"欠伸", L"あくび", L"あくび", L"", L"", L"", L""},
        {32, L"日向", L"ひなた", L"ひなた", L"", L"", L"", L"坂"},
        {32, L"忙", L"せわ", L"せわ", L"", L"", L"し", L""},
        {32, L"顕", L"あらわ", L"あらわ", L"", L"", L"に", L""},
        {32, L"露", L"あらわ", L"あらわ", L"", L"", L"に", L""},
        {32, L"崇", L"あが", L"あが", L"", L"", L"め", L""},
        {32, L"狭間", L"はざま", L"はざま", L"", L"", L"", L""},
        {32, L"間", L"はざま", L"はざま", L"", L"", L"", L""},
        {32, L"証", L"あかし", L"あかし", L"", L"", L"", L""},
        {32, L"灯", L"あか", L"明か", L"", L"", L"り", L""},
        {32, L"灯", L"あかり", L"明かり", L"", L"", L"", L"り"},
        {32, L"火傷", L"やけど", L"やけど", L"", L"", L"", L""},
        {32, L"仰", L"あお", L"あお", L"で", L"", L"ぐ|い|ぎ", L""},
        {32, L"懸", L"か", L"か", L"気に|声を|時間を|手を|鍵を|電話を", L"", L"け", L"命"},
        {32, L"序", L"つい", L"つい", L"", L"", L"で", L""},
        {32, L"次", L"つい", L"つい", L"", L"", L"でに", L""},
        {32, L"集", L"たか", L"たか", L"", L"", L"る|っ|り|ら", L""},
        {32, L"逸", L"はぐ", L"はぐ", L"", L"", L"れ", L""},
        {32, L"逸", L"はや", L"はや", L"", L"", L"る", L""},
        {32, L"蒸", L"ふ", L"ふ", L"", L"", L"か", L""},
        {32, L"寛", L"くつろ", L"くつろ", L"", L"", L"", L""},
        {32, L"徒", L"いたずら", L"いたずら", L"", L"", L"", L""},
        {32, L"徒", L"あだ", L"あだ", L"", L"", L"", L""},
        {32, L"縁", L"ゆかり", L"ゆかり", L"", L"", L"", L""},
        {32, L"縁", L"えにし", L"えにし", L"", L"", L"", L""},
        {32, L"戯", L"じゃ", L"じゃ", L"", L"", L"れ", L""},
        {32, L"戯", L"ざ", L"ざ", L"", L"", L"れ", L""},

        // ---- 64: Hiragana where the texts write Hiragana
        {64, L"上", L"うえ", L"うえ", L"Sの|込みの|きの|りの|みの|せの|しの", L"", L"、", L""},
        {64, L"上", L"うえ", L"うえ", L"い|な|かった|だった", L"", L"に", L""},
        {64, L"上", L"うえ", L"うえ", L"た|だ", L"", L"で", L""},
        {64, L"良さそう", L"よさそう", L"よさそう", L"", L"", L"", L""},
        {64, L"良ければ", L"よければ", L"よければ", L"", L"", L"", L""},
        {64, L"良", L"よ", L"よ", L"", L"", L"さそう", L""},
        {64, L"方", L"ほう", L"ほう", L"の|た|る|い|な", L"", L"が", L""},
        {64, L"基に", L"もとに", L"もとに", L"を", L"", L"", L""},
        {64, L"元に", L"もとに", L"もとに", L"を", L"", L"", L"戻|もど|直|なお|復|返"},
        {64, L"貯め", L"ため", L"ため", L"を", L"", L"る|て|た|よう|ら|な|ま", L""},
        {64, L"言い", L"いい", L"いい", L"が|で|と|も|ば|は|たら", L"", L"そうです|そうだ$|そうだ、|そうだよ|そうだが|そうだけ|そうだし|そうで、|そうなので|そう$|そう、|そうね|そうよ", L""},
        {64, L"見たい", L"みたい", L"みたい", L"った|んだ|れた|いた|した|てた|きた|えた|めた|けた|せた", L"あした", L"", L""},
        {64, L"診たい", L"みたい", L"みたい", L"った|んだ|れた|いた|した|てた|きた|えた|めた|けた|せた", L"あした", L"", L""},
        {64, L"観たい", L"みたい", L"みたい", L"った|んだ|れた|いた|した|てた|きた|えた|めた|けた|せた", L"あした", L"", L""},
        {64, L"解い", L"とい", L"とい", L"O", L"", L"て|た", L""},
        {64, L"着け", L"つけ", L"つけ", L"身に|マスクを|マスクは|マスクも|マスク", L"", L"る|て|た|さ|よ|な|ら|ま", L""},
        {64, L"置かれ", L"おかれ", L"おかれ", L"に", L"", L"ましては|ましても", L""},
        {64, L"当て", L"あて", L"あて", L"", L"", L"もなく", L""},
        {64, L"お有り", L"おあり", L"おあり", L"", L"", L"", L""},
        {64, L"申した", L"もうした", L"もうした", L"、|^|N", L"", L"$", L""},
        {64, L"立っ", L"たっ", L"たっ", L"いつまで|何年|何日|何か月|いくら|どれだけ|年", L"", L"ても", L""},
        {64, L"優れ", L"すぐれ", L"すぐれ", L"体調が|気分が|顔色が|天気が|天候が|調子が|気分の|体調の", L"", L"な|ま", L""},
        {64, L"割と", L"わりと", L"わりと", L"", L"N", L"", L""},
        {64, L"欲し芋", L"ほしいも", L"欲しいも", L"", L"", L"", L""},
        {64, L"誇り", L"ほこり", L"ほこり", L"", L"", L"が舞|が飛|がつ|が付|がた|が溜|がひど|が落|が出|が積|が目|が気|がす|を吸|を払|を取|を落|を拭|をは|を立|をかぶ|を被|の塊|の中|っぽ|だら|まみ|アレ|や髪|や汚|やゴ|やダ|や花|や砂|と汚|とり", L""},
        {64, L"分", L"ふん", L"ふん", L"犬の|猫の|鳥の|ハトの|鳩の|散歩中の|動物の|ペットの|カラスの|牛の|シカの|鹿の|ウサギの|うさぎの", L"", L"", L""},
        {64, L"九時", L"くじ", L"くじ", L"", L"", L"が引|を引|で当|が当|に当|に外|で外|で決|で選|引き|びき|運|付|つき", L""},
        {64, L"9時", L"くじ", L"くじ", L"", L"", L"が引|を引|で当|が当|に当|に外|で外|で決|で選|引き|びき|運|付|つき", L""},
        {64, L"９時", L"くじ", L"くじ", L"", L"", L"が引|を引|で当|が当|に当|に外|で外|で決|で選|引き|びき|運|付|つき", L""},
        {64, L"引き", L"ひき", L"ひき", L"風邪の|かぜの|カゼの", L"", L"始|はじめ|かけ", L""},
        {64, L"引きこも", L"ひきこも", L"ひきこも", L"", L"", L"", L""},
        {64, L"お変わり", L"おかわり", L"おかわり", L"", L"", L"して|した|し放|自由|無料|でき|をし|をく|をお願|をもら|をた|が無|が自|でお", L""},
        {64, L"言う", L"いう", L"いう", L"ああ|そう|こう|どう", L"", L"K|ふう|こと|もの|わけ|とき|のが|のは|のも|のを", L"う"},
        {64, L"鳴", L"な", L"な", L"礼儀が|しつけが|躾が|マナーが|態度が|接客が", L"", L"っ", L""},
        {64, L"水揚げ", L"みずあげ", L"水あげ", L"", L"", L"なく|ない|なか|て|すぎ", L""},
        {64, L"仮名", L"かな", L"カナ", L"全角|半角", L"", L"", L""},
        {64, L"良し", L"よし", L"よし", L"それで|これで|て|ば", L"", L"、|と|$", L""},
        {64, L"良い", L"よい", L"よい", L"の", L"", L"", L""},
        {64, L"行", L"い", L"い", L"納得の|納得が|納得|満足の|合点が", L"", L"く|か|け|っ", L""},
        {64, L"頂戴", L"ちょうだい", L"ちょうだい", L"返事|電話|連絡|メール|て|を|^|、|T|も", L"", L"$|ね|よ|って|と|な", L""},
        {64, L"お使い", L"おつかい", L"おつかい", L"", L"", L"に行|に出|にいっ|にいく|にいき|にいか|に頼|の途中|を頼|から帰", L""},
        {64, L"当たり", L"あたり", L"あたり", L"Sに|るに", L"", L"、", L""},
        {64, L"辺り", L"あたり", L"あたり", L"た|だ", L"", L"", L""},
        {64, L"最も", L"もっとも", L"もっとも", L"", L"", L"、|だと|だが|だけ|だよ|だね|だっ|だ、|だ$|です|でし|でしょ|な意|な指|な話|な疑|な理|なご|なこ|なの|らし|$", L""},
        {64, L"内容", L"ないよう", L"ないよう", L"が|も|ことの|事の", L"K事の", L"、", L""},
        {64, L"内容", L"ないよう", L"ないよう", L"ことの|事の|漏れの|間違いの|支障の|不備の", L"K事の", L"に|お|ご", L"につ|に関|に目"},
        {64, L"帰", L"かえ", L"かえ", L"卵、|卵が|卵は|卵も|ひなが|ヒナが|雛が|無事に|一斉に|次々と|次々に|やっと|ついに|もうすぐ", L"", L"っ|り|る|ら", L"", L"卵|ひな|ヒナ|雛|幼虫|ふ化|孵化|産卵"},
        {64, L"羨まし", L"うらやまし", L"うらやまし", L"", L"", L"", L""},
        {64, L"潰れ", L"つぶれ", L"つぶれ", L"", L"押し|酔い|すり|叩き|飲み", L"", L""},
        {64, L"引", L"ひ", L"ひ", L"油を|オイルを|バターを", L"", L"い|く|き|か", L""},
        {64, L"跳ね", L"はね", L"はね", L"油が|泥が|水が", L"", L"る|て|た|な|ま", L"返|上|飛"},
        {64, L"隙間風", L"すきまかぜ", L"すきま風", L"", L"", L"", L""},
        {64, L"ひと目", L"ひとめ", L"一目", L"", L"", L"で|見", L""},
        {64, L"一人ひとり", L"ひとりひとり", L"一人一人", L"", L"", L"", L""},
        {64, L"叔父さん", L"おじさん", L"おじさん", L"", L"", L"", L""},
        {64, L"伯父さん", L"おじさん", L"おじさん", L"", L"", L"", L""},
        {64, L"叔母さん", L"おばさん", L"おばさん", L"", L"", L"", L""},
        {64, L"伯母さん", L"おばさん", L"おばさん", L"", L"", L"", L""},
        {64, L"御用", L"ごよう", L"ご用", L"", L"", L"の|が|は|件|命|で|も|、|$", L""},
        {64, L"巡", L"めぐ", L"めぐ", L"を", ADDY_N1210_PLACE, L"っ|り|る", L"り歩|る旅|るツ|る散|る観"},
        {2, L"めぐ", L"", L"巡", ADDY_N1210_PLACE, L"", L"っ|り|る|ろ|ら|れ", L""},
    };
    return rows;
}

class Pass {
public:
    explicit Pass(const Input& in) : _in(in), _t(in.text) {}

    bool Run(std::wstring& out) {
        if (_in.reading.empty() || _in.reading.size() > 60 || _t.empty() || _t.size() > 60) return false;
        _alone = _in.left.empty() && _in.right.empty();
        // one word typed alone keeps the dictionary's spelling: the reading is a key of the model, or the text has no
        // particle or ending (給与振り込み)
        if (_alone) {
            uint32_t cnt = 0;
            if (_in.dict.Lookup(_in.reading, cnt) || _t.find_first_of(L"をがはにでともへのだた、。？！") == std::wstring::npos) return false;
        }
        if (_in.bits & 4) SplitWords();
        if (_in.bits & 1) CompoundVerbs();
        // cheap filter: every character of a row's `from` must be in the text (hashed to 64 bits)
        const std::vector<Row>& rows = Rows();
        static const std::vector<uint64_t> need = [&] { std::vector<uint64_t> v; for (const Row& r : rows) v.push_back(CharBits(r.from)); return v; }();
        _have = CharBits(_t);
        for (size_t i = 0; i < rows.size(); ++i) if ((need[i] & ~_have) == 0 && (_in.bits & rows[i].bit)) Apply(rows[i]);
        if (_in.bits & 2) { GoOut(); Sounds(); PassAway(); }
        if (_in.bits & 8) Quit();
        if (_in.bits & 16) AsSoonAs();
        if (_in.bits & 32) MixedWords();
        if (_in.bits & 64) Peel();
        if (_in.bits & 256) QuestionKa();
        if (!_changed || _t == _in.text) return false;
        out = _t;
        return true;
    }

private:
    static bool IsKanji(wchar_t c) { return (c >= 0x4E00 && c <= 0x9FFF) || (c >= 0x3400 && c <= 0x4DBF) || c == L'々'; }
    static bool IsHira(wchar_t c) { return c >= 0x3041 && c <= 0x3096; }
    static bool IsKata(wchar_t c) { return (c >= 0x30A1 && c <= 0x30FA) || c == L'ー'; }
    static wchar_t Hira(wchar_t c) { return (c >= 0x30A1 && c <= 0x30F6) ? (wchar_t)(c - 0x60) : c; }
    static bool IsPunct(wchar_t c) { return c == 0 || std::wstring_view(L"、。，．,.！？!?…・「」『』（）() 　\r\n").find(c) != std::wstring_view::npos; }

    // the k-th character (1 = nearest) before position p of the text / the k-th (0 = nearest) from position e on
    wchar_t Before(size_t p, size_t k) const {
        if (p >= k) return _t[p - k];
        const size_t b = k - p;
        return _in.left.size() >= b ? _in.left[_in.left.size() - b] : 0;
    }
    wchar_t After(size_t e, size_t k, bool asReading) const {
        if (e + k < _t.size()) return _t[e + k];
        const std::wstring& s = asReading ? _in.rightRd : _in.right;
        const size_t i = e + k - _t.size();
        return i < s.size() ? s[i] : 0;
    }

    // ---- alignment of the text with the reading (bit masks over reading positions)
    void Align() {
        if (_aligned == _t) return;
        const size_t n = _t.size(), m = _in.reading.size();
        const uint64_t full = m >= 63 ? ~0ull : ((1ull << (m + 1)) - 1);
        auto maskOf = [&](wchar_t c) { uint64_t v = 0; c = Hira(c); for (size_t i = 0; i < m; ++i) if (_in.reading[i] == c) v |= 1ull << i; return v; };
        _f.assign(n + 1, 0);
        _b.assign(n + 1, 0);
        _f[0] = 1;
        _b[n] = 1ull << m;
        auto free = [&](wchar_t c) { return !(IsHira(c) || IsKata(c) || IsPunct(c)); };
        for (size_t i = 0; i < n; ++i) {
            if (free(_t[i])) for (int L = IsKanji(_t[i]) ? 1 : 0; L <= 6; ++L) _f[i + 1] |= (_f[i] << L) & full;
            else _f[i + 1] = ((_f[i] & maskOf(_t[i])) << 1) & full;
        }
        for (size_t i = n; i-- > 0;) {
            if (free(_t[i])) for (int L = IsKanji(_t[i]) ? 1 : 0; L <= 6; ++L) _b[i] |= _b[i + 1] >> L;
            else _b[i] = (_b[i + 1] >> 1) & maskOf(_t[i]);
        }
        _aligned = _t;
    }
    // may t[p, p + len) be read rd?
    bool Reads(size_t p, size_t len, std::wstring_view rd) {
        Align();
        for (size_t s = 0; s + rd.size() <= _in.reading.size(); ++s) {
            if (!((_f[p] >> s) & 1) || !((_b[p + len] >> (s + rd.size())) & 1)) continue;
            if (_in.reading.compare(s, rd.size(), rd.data(), rd.size()) == 0) return true;
        }
        return false;
    }
    // the reading of t[p, p + len) when there is only one, else ""
    std::wstring ReadingOf(size_t p, size_t len) {
        Align();
        std::wstring got;
        int found = 0;
        for (size_t s = 0; s <= _in.reading.size(); ++s) {
            if (!((_f[p] >> s) & 1)) continue;
            for (size_t e = s + 1; e <= _in.reading.size(); ++e) {
                if (!((_b[p + len] >> e) & 1)) continue;
                if (++found > 1) return L"";
                got = _in.reading.substr(s, e - s);
            }
        }
        return got;
    }

    bool IsSahen(const std::wstring& surface, const std::wstring& rd) const {
        uint32_t cnt = 0;
        const AddyStatToken* toks = rd.empty() ? nullptr : _in.dict.Lookup(rd, cnt);
        for (uint32_t q = 0; toks && q < cnt; ++q) {
            if (_in.dict.GroupOf(toks[q].lid) == MappedStatDict::G_SAHEN && _in.dict.Surface(toks[q]) == surface) return true;
        }
        return false;
    }
    // the Kanji run ending k characters before p is a verbal noun (確認, 予算編成 by its last two Kanji ...)
    bool SahenEndsAt(size_t p, size_t k) {
        std::wstring run;
        size_t j = k + 1;
        for (; IsKanji(Before(p, j)) && run.size() < 6; ++j) run.insert(run.begin(), Before(p, j));
        if (run.size() < 2) return false;
        std::wstring rd;
        if (p >= k + run.size()) {
            rd = ReadingOf(p - k - run.size(), run.size());
        } else if (p == 0 || k + run.size() - p <= _in.prev.size()) {
            // in the clause before: strip its Kana ends off its reading
            if (p != 0 || _in.prevRd.empty()) return false;
            size_t a = _in.prev.size() - k - run.size(), z = k;
            if (_in.prev.size() < k + run.size()) return false;
            if (_in.prevRd.size() <= a + z) return false;
            for (size_t i = 0; i < a; ++i) if (_in.prevRd[i] != Hira(_in.prev[i])) return false;
            for (size_t i = 0; i < z; ++i) if (_in.prevRd[_in.prevRd.size() - 1 - i] != Hira(_in.prev[_in.prev.size() - 1 - i])) return false;
            rd = _in.prevRd.substr(a, _in.prevRd.size() - a - z);
        }
        if (rd.empty()) return false;
        if (IsSahen(run, rd)) return true;
        if (run.size() > 2) for (size_t i = 2; i + 1 < rd.size(); ++i) if (IsSahen(run.substr(run.size() - 2), rd.substr(i))) return true;
        return false;
    }

    bool LeftIs(size_t p, std::wstring_view pat) {
        size_t k = 0;
        for (size_t i = pat.size(); i-- > 0;) {
            const wchar_t c = pat[i], ch = Before(p, k + 1);
            if (c == L'^') { if (!IsPunct(ch)) return false; }
            else if (c == L'S') return i == 0 && SahenEndsAt(p, k);
            else if (c == L'K') { if (!IsKanji(ch)) return false; }
            else if (c == L'T') { if (!IsKata(ch)) return false; }
            else if (c == L'N') { if (!IsKanji(ch) && !IsKata(ch)) return false; }
            else if (c == L'H') { if (!IsHira(ch)) return false; }
            else if (c == L'O') { if (std::wstring_view(L"いきぎしちびみりえけげせてべめれ").find(ch) == std::wstring_view::npos || !ch || !IsKanji(Before(p, k + 2))) return false; }
            else if (ch != c) return false;
            ++k;
        }
        return true;
    }
    bool RightIsIn(size_t e, std::wstring_view pat, bool asReading) const {
        for (size_t i = 0; i < pat.size(); ++i) {
            const wchar_t c = pat[i], ch = After(e, i, asReading);
            if (c == L'$') { if (!IsPunct(ch)) return false; }
            else if (c == L'K') { if (!IsKanji(ch)) return false; }
            else if (c == L'T') { if (!IsKata(ch)) return false; }
            else if (c == L'N') { if (!IsKanji(ch) && !IsKata(ch)) return false; }
            else if (c == L'H') { if (!IsHira(ch)) return false; }
            else if (ch != c) return false;
        }
        return true;
    }
    bool AnyLeft(size_t p, std::wstring_view list) {
        for (size_t s = 0; s <= list.size();) {
            size_t z = list.find(L'|', s);
            if (z == std::wstring_view::npos) z = list.size();
            if (z > s && LeftIs(p, list.substr(s, z - s))) return true;
            s = z + 1;
        }
        return false;
    }
    bool AnyRight(size_t e, std::wstring_view list) const {
        for (size_t s = 0; s <= list.size();) {
            size_t z = list.find(L'|', s);
            if (z == std::wstring_view::npos) z = list.size();
            if (z > s && (RightIsIn(e, list.substr(s, z - s), true) || RightIsIn(e, list.substr(s, z - s), false))) return true;
            s = z + 1;
        }
        return false;
    }

    // one of the words is in the sentence
    bool InSentence(std::wstring_view list) const {
        for (size_t s = 0; s <= list.size();) {
            size_t z = list.find(L'|', s);
            if (z == std::wstring_view::npos) z = list.size();
            const std::wstring_view w = list.substr(s, z - s);
            if (!w.empty() && (_in.left.find(w) != std::wstring::npos || _t.find(w) != std::wstring::npos || _in.right.find(w) != std::wstring::npos)) return true;
            s = z + 1;
        }
        return false;
    }

    static uint64_t CharBits(std::wstring_view s) { uint64_t m = 0; for (wchar_t c : s) m |= 1ull << (((uint32_t)c * 40503u >> 8) & 63); return m; }

    void Replace(size_t p, size_t len, std::wstring_view to) {
        _t.replace(p, len, to.data(), to.size());
        _have |= CharBits(to);
        _changed = true;
    }

    void Apply(const Row& r) {
        const std::wstring_view from = r.from, rd = r.rd, to = r.to;
        if (from == to) return;
        for (size_t p = _t.find(from); p != std::wstring::npos; p = _t.find(from, p + 1)) {
            if (_alone && _t.size() == from.size()) return;
            if (*r.l && !AnyLeft(p, r.l)) continue;
            if (*r.nl && AnyLeft(p, r.nl)) continue;
            if (*r.r && !AnyRight(p + from.size(), r.r)) continue;
            if (*r.nr && AnyRight(p + from.size(), r.nr)) continue;
            if (*r.ctx && !InSentence(r.ctx)) return;
            if (!rd.empty() && !Reads(p, from.size(), rd)) continue;
            Replace(p, from.size(), to);
            p += to.size() - 1;
        }
    }

    // ---- 1: verbs without homophones that the model reads as one Hiragana word
    void CompoundVerbs() {
        // cheap test first: some Hiragana stretch of the text is such a verb
        bool maybe = false;
        for (size_t i = 0; i < _t.size() && !maybe; ++i) {
            if (!IsHira(_t[i])) continue;
            size_t j = i;
            while (j < _t.size() && IsHira(_t[j])) ++j;
            for (size_t a = i; a + 3 <= j && !maybe; ++a) {
                auto cur = _in.dict.Root();
                for (size_t len = 1; len <= 7 && a + len <= j && !maybe && _in.dict.Advance(cur, _t[a + len - 1]); ++len) {
                    uint32_t cnt = 0;
                    const AddyStatToken* toks = len >= 3 ? _in.dict.Exact(cur, cnt) : nullptr;
                    maybe = toks && !BestKanji(_t.substr(a, len), toks, cnt, -1, -1).empty();
                }
            }
            i = j;
        }
        if (!maybe) return;
        StatLattice lat;
        StatResult res;
        if (!lat.Build(_in.dict, _in.reading, {}) || lat.ConstrainedCost(0, _in.reading.size(), _t, &res) >= StatLattice::kInf) return;
        size_t at = 0;
        long shift = 0;
        for (const auto& w : res.words) {
            const size_t p = at;
            at += w.surface.size();
            const std::wstring rd = _in.reading.substr(w.start, w.end - w.start);
            if (w.surface != rd || rd.size() < 3 || _in.dict.GroupOf(w.lid) != MappedStatDict::G_VERB) continue;
            uint32_t cnt = 0;
            const AddyStatToken* toks = _in.dict.Lookup(rd, cnt);
            const std::wstring k = BestKanji(rd, toks, cnt, w.lid, w.rid);
            if (k.empty()) continue;
            const size_t q = (size_t)((long)p + shift);
            if (_alone && _t.size() == rd.size()) continue;
            const wchar_t nx = After(q + rd.size(), 0, true);
            if ((nx >= L'A' && nx <= L'Z') || (nx >= 0xFF21 && nx <= 0xFF3A)) continue; // つみたてNISA
            if (rd.compare(0, 4, L"うかがい") == 0 || rd.compare(0, 4, L"うかがう") == 0 || rd.compare(0, 4, L"うかがっ") == 0 ||
                rd.compare(0, 4, L"うかがわ") == 0) {
                // 様子 / 機会 / 顔色を + うかがう is 窺う
                if (AnyLeft(q, L"様子を|機会を|チャンスを|顔色を|隙を|すきを|出方を|動向を|反応を|中を|タイミングを|鼻息を")) continue;
            }
            Replace(q, rd.size(), k);
            shift += (long)k.size() - (long)rd.size();
        }
    }
    // the Kanji spelling of the Hiragana verb form rd ("" = none, or it is conventionally Hiragana)
    std::wstring BestKanji(const std::wstring& rd, const AddyStatToken* toks, uint32_t cnt, int lid, int rid) const {
        std::wstring best;
        int bestGap = INT_MIN;
        for (uint32_t a = 0; toks && a < cnt; ++a) {
            if (_in.dict.GroupOf(toks[a].lid) != MappedStatDict::G_VERB || _in.dict.Surface(toks[a]) != rd) continue;
            if (lid >= 0 && (toks[a].lid != lid || toks[a].rid != rid)) continue;
            int bc = INT_MAX;
            std::wstring bs;
            for (uint32_t q = 0; q < cnt; ++q) {
                if (toks[q].lid != toks[a].lid || toks[q].rid != toks[a].rid || (int)toks[q].cost >= bc) continue;
                const std::wstring_view s = _in.dict.Surface(toks[q]);
                bool ok = false;
                for (wchar_t c : s) {
                    if (IsKanji(c)) { ok = true; if (c != L'々' && !_in.jouyou(c)) { ok = false; break; } }
                    else if (!IsHira(c)) { ok = false; break; }
                }
                if (!ok) continue;
                bc = toks[q].cost;
                bs = std::wstring(s);
            }
            if (bs.empty()) continue;
            const int gap = (int)toks[a].cost - bc;
            if (gap < _in.verbGap || gap <= bestGap) continue;
            // two or more Kanji, or a first Kanji of three or more Kana
            size_t nk = 0, run = 0, tail = 0;
            for (wchar_t c : bs) if (IsKanji(c)) ++nk;
            while (run < bs.size() && IsKanji(bs[run])) ++run;
            tail = bs.size() - run;
            const size_t stem = nk == 1 && run == 1 && rd.size() > tail && rd.compare(rd.size() - tail, tail, bs, run, tail) == 0 ? rd.size() - tail : 0;
            if (nk < 2 && stem < 3) continue;
            if (Conventional(rd, bs)) continue;
            best = bs;
            bestGap = gap;
        }
        return best;
    }
    static bool Conventional(const std::wstring& rd, const std::wstring& s) {
        static constexpr std::wstring_view kHead[] = {
            L"いただ", L"くださ", L"はや", L"はかど", L"むく", L"まね", L"しま", L"ござ", L"つな", L"かしこま", L"はしゃ", L"こだわ",
            L"つまず", L"ねだ", L"ぐず", L"のしかか", L"ほほえ", L"くつろ", L"いたわ", L"ねぎら", L"かし", L"ほぐ", L"ほど", L"あらが",
            L"いじ", L"たくら", L"かが", L"ごまか", L"ふざけ", L"こわば", L"こなす", L"こなし", L"もてな", L"もて", L"みな", L"はぐ",
            L"たず", L"うかがえ", L"でき", L"さまよ", L"ふさわ", L"なつ", L"うらや", L"とら", L"わか", L"かか", L"かま", L"よみがえ",
            L"うなず", L"つぶや", L"ささや", L"すが", L"ためら", L"うろた", L"もたら", L"おっしゃ", L"いらっしゃ", L"なさ", L"たま",
            L"あふれ", L"こぼ", L"もれ", L"すす", L"かぶ", L"とど", L"あず", L"かな", L"まかな", L"あなど", L"かけも", L"ゆだ", L"おだ", L"しの", L"なり", L"なら"};
        for (auto h : kHead) if (rd.size() >= h.size() && rd.compare(0, h.size(), h.data(), h.size()) == 0) return true;
        for (wchar_t c : std::wstring_view(L"頂労寛弄拘企抗屈解萎羨畏為居御")) if (s.find(c) != std::wstring::npos) return true;
        return false;
    }

    // ---- 2
    // して | で | かける: the clause boundary fell inside 出かける (外に干した|ままで|かけた)
    void GoOut() {
        const size_t n = _t.size();
        if (n >= 2 && _t[n - 1] == L'で' && _in.reading.back() == L'で' && (Before(n - 1, 1) == L'て' || Before(n - 1, 1) == L'で' || (Before(n - 1, 1) == L'ま' && Before(n - 1, 2) == L'ま')) &&
            !(Before(n - 1, 1) == L'ま' && Before(n - 1, 3) == L'の')) {
            static constexpr std::wstring_view kNext[] = {L"かけた", L"かける", L"かけて", L"かけま", L"かけよ", L"かけち", L"かけら", L"かけな"};
            for (auto s : kNext) {
                if (_in.rightRd.compare(0, s.size(), s.data(), s.size()) != 0) continue;
                if (_in.rightRd.compare(0, 4, L"かけなお") == 0 || _in.rightRd.compare(0, 4, L"かけてお") == 0) return;
                Replace(n - 1, 1, L"出");
                return;
            }
        }
        // ... and the clause after it is かける, not 書ける / 掛ける
        if (!_in.prev.empty() && _in.prev.back() == L'出' && !_in.prevRd.empty() && _in.prevRd.back() == L'で' && _in.reading.compare(0, 2, L"かけ") == 0 &&
            _t.size() >= 2 && IsKanji(_t[0]) && _t[1] == L'け' && Reads(0, 1, L"か")) {
            Replace(0, 1, L"か");
        }
    }

    // a thing that sounds + が (も / は) + (adverb) + なる -> 鳴る
    void Sounds() {
        static constexpr std::wstring_view kForms[] = {L"なっ", L"なる", L"なら", L"なり", L"なれ"};
        static constexpr std::wstring_view kThings[] = {
            L"電話", L"携帯", L"スマホ", L"ベル", L"チャイム", L"アラーム", L"目覚まし", L"目覚まし時計", L"目覚ましが", L"呼び鈴", L"インターホン", L"インターフォン",
            L"ブザー", L"サイレン", L"警報", L"警報音", L"警報器", L"警報機", L"鐘", L"鈴", L"風鈴", L"太鼓", L"雷", L"着信音", L"通知音", L"通知", L"おなか",
            L"お腹", L"腹", L"クラクション", L"タイマー", L"コード", L"汽笛", L"ホイッスル", L"着信", L"音楽", L"オルゴール", L"楽器", L"口笛", L"指", L"弦"};
        // what may follow each form: なった / なって / なっち, なる, ならな / ならず / ならせ / ならし, なりま / なりっ / なり出 ..., なれば
        static constexpr std::wstring_view kNext[] = {L"たてち", L"", L"なずさせし", L"まっ出だや続つ響ひは", L"ば"};
        for (size_t idx = 0; idx < 5; ++idx) {
            const size_t p = _t.find(kForms[idx]);
            if (p == std::wstring::npos) continue;
            const wchar_t n0 = After(p + 2, 0, true);
            if (!kNext[idx].empty() && (n0 == 0 || kNext[idx].find(n0) == std::wstring_view::npos)) continue;
            const wchar_t b = Before(p, 1);
            // に / と / く / う directly before it is the verb become, a noun is the copula; 〜て|ならない is "cannot help"
            if (b == L'に' && AnyLeft(p, L"時に|分に|朝に|夜中に|早くに")) {
                // 目覚まし、毎朝五時に|なる: only a bell does that at an hour
                const std::wstring s = _in.left + _t.substr(0, p);
                bool bell = false;
                for (const wchar_t* w : {L"目覚まし", L"アラーム", L"タイマー", L"チャイム", L"ベル", L"サイレン", L"鐘", L"時報"}) if (s.find(w) != std::wstring::npos) bell = true;
                if (bell && s.find(L"になる") == std::wstring::npos) { Replace(p, 1, L"鳴"); return; }
            }
            if (b == L'と' || b == L'く' || b == L'う' || IsKanji(b) || b == 0 || (b == L'に' && Before(p, 2) != L'急')) continue;
            if (idx == 2 && (b == L'て' || b == L'で')) continue;
            // the nearest が / も / は phrase before it
            std::wstring s = _in.left + _t.substr(0, p);
            size_t g = std::wstring::npos;
            for (size_t i = s.size(); i-- > 0 && s.size() - i <= 9;) {
                if (s[i] == L'、' || s[i] == L'。') break;
                if (s[i] != L'が' && s[i] != L'も' && s[i] != L'は') continue;
                bool hit = false;
                for (auto k : kThings) if (i >= k.size() && s.compare(i - k.size(), k.size(), k.data(), k.size()) == 0) { hit = true; break; }
                if (hit) { g = i; break; }
                if (s[i] == L'が') break;
            }
            if (g == std::wstring::npos) {
                // the が phrase, then a pause: インターホンが、急に|ならなくなりました
                const size_t c = s.rfind(L'、');
                if (c != std::wstring::npos && c >= 2 && s.size() - c <= 7 && (s[c - 1] == L'が' || s[c - 1] == L'は')) {
                    for (auto k : kThings) if (c - 1 >= k.size() && s.compare(c - 1 - k.size(), k.size(), k.data(), k.size()) == 0) { g = c - 1; break; }
                }
            }
            if (g == std::wstring::npos) continue;
            // nothing between them that なる (become) could take
            const std::wstring mid = s.substr(g + 1);
            if (!mid.empty() && (mid.back() == L'く' || mid.back() == L'と' || (mid.back() == L'に' && mid.find(L"急に") == std::wstring::npos && mid.find(L"時に") == std::wstring::npos &&
                                                                               mid.find(L"中に") == std::wstring::npos && mid.find(L"分に") == std::wstring::npos))) continue;
            Replace(p, 1, L"鳴");
            return;
        }
    }

    // a person or a pet + が / は / も + なくなった / なくなり / なくなる -> 亡くなる
    void PassAway() {
        for (const wchar_t* f : {L"なくなっ", L"なくなり", L"なくなる", L"なくなら", L"鳴くなっ", L"泣くなっ"}) {
            const size_t p = _t.find(f);
            if (p == std::wstring::npos) continue;
            if (_t[p] != L'な' && IsPunct(Before(p, 1)) == false) { Replace(p, 1, L"な"); } // 犬が鳴くなった
            const wchar_t c = Before(p, 1);
            if ((IsPunct(c) || c == L'は' || c == L'に') && AnyRight(p + 4, L"てから|た日|た方|た人|た後|たあと|たとき|た時|た場合")) {
                // 相続税の申告は、|なくなってから: the sentence is about a death
                const std::wstring s = _in.left + _t + _in.right;
                bool death = false;
                for (const wchar_t* w : {L"相続", L"遺産", L"葬儀", L"葬式", L"法要", L"法事", L"喪", L"香典", L"命日", L"納骨", L"遺言", L"四十九日", L"一周忌", L"お墓", L"位牌"}) if (s.find(w) != std::wstring::npos) death = true;
                if (death) { Replace(p, 1, L"亡"); return; }
            }
            if (c != L'が' && c != L'は' && c != L'も') continue;
            static constexpr std::wstring_view kPeople =
                L"作者が|著者が|筆者が|患者が|患者さんが|被害者が|創業者が|記者が|関係者が|高齢者が|配偶者が|所有者が|契約者が|相続人が|名義人が|本人が|"
                L"父が|母が|親が|両親が|祖父が|祖母が|祖父母が|夫が|妻が|兄が|姉が|弟が|妹が|息子が|娘が|愛犬が|愛猫が|犬が|猫が|恩師が|先生が|教授が|社長が|会長が|"
                L"俳優が|女優が|歌手が|選手が|監督が|作家が|画家が|漫画家が|友人が|知人が|親戚が|主人が|旦那が|おじが|おばが|叔父が|叔母が|さんが|ちゃんが|くんが|"
                L"王が|天皇が|ペットが|ウサギが|ハムスターが|師匠が|同僚が|上司が|"
                L"祖父は|祖母は|父は|母は|夫は|妻は|兄は|姉は|弟は|妹は|愛犬は|犬は|猫は|恩師は|作者は|作家は|本人は|祖父も|祖母も|父も|母も";
            if (!AnyLeft(p, kPeople)) continue;
            Replace(p, 1, L"亡");
            return;
        }
    }

    // ---- 4: a word the clause boundary cut in two, each half left in Hiragana (結婚|ってな|んだろう, 炊飯器の|うち|がまを,
    // つけないとは|しれない, ご挨拶に|うかが|わせて). The clause before the cut writes the Kanji when the reading after it goes on
    // as the word does; the clause after it follows when it sees that this has been done.
    struct Cut { const wchar_t* a; const wchar_t* b; const wchar_t* ta; const wchar_t* tb; const wchar_t* l; const wchar_t* nl; const wchar_t* r; };
    void SplitWords() {
        static constexpr Cut kCuts[] = {
            {L"な", L"ん", L"何", L"", L"って|は|とは|これ|それ|あれ", L"", L"だろう|だろ|だっけ|だった|ですか|でしょう|なの|なん"},
            {L"は", L"しれ", L"走", L"れ", L"と|く|ば|を|が|で|ず|も|に|T", L"何と|誰と|だれと|どこと|いつと|なんと|かと|これで|それで", L"な|た|る|て|ま|ば"},
            {L"は", L"じめ", L"始", L"め", L"O", L"", L"る|た|て|ま|が|の|に|は"},
            {L"は", L"い", L"入", L"", L"たくさん|いっぱい", L"人がたくさん|人がいっぱい|人もたくさん", L"る|り|っ|ら|れ"},
            {L"うち", L"がま", L"内", L"釜", L"の|^|、", L"その|この|あの|どの", L"を|は|が|に|の|も|で|と|、|$"},
            {L"うかが", L"わ", L"伺", L"わ", L"に|、|^|て|も|を", L"様子を|機会を|顔色を|出方を|動向を|反応を", L"せ|れ|な"},
            {L"な", L"まで", L"生", L"で", L"て|を|が", L"", L"見|み|観|聴|き|食|た|飲|の"},
        };
        const size_t n = _t.size();
        for (const Cut& c : kCuts) {
            const std::wstring_view a = c.a, b = c.b, ta = c.ta, tb = c.tb;
            // the clause before the cut
            if (n >= a.size() && _in.reading.size() >= a.size() && _t.compare(n - a.size(), a.size(), a.data(), a.size()) == 0 &&
                _in.reading.compare(_in.reading.size() - a.size(), a.size(), a.data(), a.size()) == 0 &&
                _in.rightRd.compare(0, b.size(), b.data(), b.size()) == 0 && AnyLeft(n - a.size(), c.l) && !(*c.nl && AnyLeft(n - a.size(), c.nl)) &&
                AnyRight(n + b.size(), c.r)) {
                Replace(n - a.size(), a.size(), ta);
                return;
            }
            // the clause after it
            const std::wstring& pr = _in.prevRd;
            if (pr.size() < a.size() || pr.compare(pr.size() - a.size(), a.size(), a.data(), a.size()) != 0 || _in.prev.size() < ta.size() ||
                _in.prev.compare(_in.prev.size() - ta.size(), ta.size(), ta.data(), ta.size()) != 0 || _in.reading.compare(0, b.size(), b.data(), b.size()) != 0) continue;
            std::wstring rest = _in.reading.substr(b.size());
            if (_t.compare(0, b.size(), b.data(), b.size()) == 0) rest = _t.substr(b.size());
            _t = std::wstring(tb) + rest;
            _changed = true;
            return;
        }
    }

    // ---- 64: 皮を厚めに|向く, 卵は冷やしてから|向く: peeling is むく, turning is 向く
    void Peel() {
        const size_t p = _t.find(L'向');
        if (p == std::wstring::npos) return;
        const wchar_t n0 = After(p + 1, 0, true);
        if (!n0 || std::wstring_view(L"くいきけこ").find(n0) == std::wstring_view::npos || !Reads(p, 1, L"む")) return;
        if (AnyLeft(p, L"へ|方を|ほうを|横を|上を|下を|前を|後ろを|右を|左を|そっぽを|気が|足が|に") && !AnyLeft(p, L"めに|うちに|前に|ように|きれいに|簡単に|上手に")) return;
        const std::wstring s = _in.left + _t.substr(0, p);
        for (const wchar_t* w : {L"皮", L"殻", L"みかん", L"りんご", L"リンゴ", L"卵", L"栗", L"玉ねぎ", L"タマネギ", L"じゃがいも", L"エビ", L"桃", L"梨", L"柿", L"バナナ", L"にんじん", L"大根"}) {
            if (s.find(w) != std::wstring::npos) { Replace(p, 1, L"む"); return; }
        }
    }

    // ---- 256: 必要か、不要か / 果物か / いくら必要か心配だ: the question か written as the suffix 化
    void QuestionKa() {
        static constexpr std::wstring_view kAsk[] = {L"いくら", L"どれ", L"どの", L"どう", L"どち", L"どっち", L"何", L"いつ", L"誰", L"どこ", L"なぜ", L"どんな"};
        for (size_t p = _t.find(L'化'); p != std::wstring::npos; p = _t.find(L'化', p + 1)) {
            const wchar_t c = Before(p, 1);
            if (!c || !Reads(p, 1, L"か")) continue;
            bool q = false;
            if (IsHira(c)) {
                q = LeftIs(p, L"O"); // 負けか, 一戸建てか (not 見える化)
            } else if ((IsKanji(c) || IsKata(c)) && (IsKanji(Before(p, 2)) || IsKata(Before(p, 2)))) { // not 変化, 文化, 消化 ...
                const std::wstring s = _in.left + _t.substr(0, p);
                // another か before it: 野菜か|果物か, 必要か、不要か
                bool other = false;
                for (size_t i = 1; i + 1 < s.size() && !other; ++i) {
                    if (s[i] != L'か') continue;
                    const wchar_t a = s[i - 1], b = s[i + 1];
                    const bool noun = (IsKanji(a) && std::wstring_view(L"何誰幾度静確豊僅密細明朗定遥").find(a) == std::wstring_view::npos) || IsKata(a);
                    if ((noun || a == L'る' || a == L'の') && (b == L'、' || ((IsKanji(b) || IsKata(b)) && noun))) other = true;
                }
                if (other && AnyRight(p + 1, L"は|、|$|で悩|で迷|が分|がわ|が決|が問|を決|を選|を判|を調|を聞|を確|と聞|と思|も分|もわ")) q = true;
                if (!q && AnyRight(p + 1, L"心配|不安|不明|分か|わか|知|聞|教|調|迷|悩|が分|がわ|は分|はわ|は不|を調|を確|を聞|を知|を教|も分|もわ")) {
                    for (auto w : kAsk) if (s.find(w) != std::wstring::npos) { q = true; break; }
                }
            }
            if (q) Replace(p, 1, L"か");
        }
    }

    // ---- 8: やめる without を / は / の before it, in a sentence about work or lessons
    void Quit() {
        const size_t p = _t.find(L"やめ");
        if (p == std::wstring::npos) return;
        static constexpr std::wstring_view kForm = L"るたてよまさな";
        const wchar_t n = After(p + 2, 0, true);
        if (!n || kForm.find(n) == std::wstring_view::npos) return;
        if (n == L'て' && (After(p + 2, 1, true) == L'ほ' || After(p + 2, 1, true) == L'く' || IsPunct(After(p + 2, 1, true)))) return; // やめて！ やめてください
        if (!AnyLeft(p, L"が|急に|突然|てから|月で|年で|末で|いっぱいで|限りで|日で|歳で|代で|近々|もうすぐ|来月|今月|先に|一緒に|次々に|すぐに|後に|前に|か月で")) return;
        const std::wstring s = _in.left + _t + _in.right;
        static constexpr std::wstring_view kWork[] = {
            L"仕事", L"会社", L"職場", L"退職", L"有給", L"有休", L"転職", L"同僚", L"上司", L"部下", L"先輩", L"後輩", L"社員", L"店長", L"部活", L"バイト", L"パート",
            L"前職", L"勤務", L"勤め", L"部長", L"課長", L"社長", L"入社", L"新人", L"スタッフ", L"店員", L"職員", L"看護師", L"美容師", L"担当者", L"部員", L"サークル",
            L"監督", L"コーチ", L"引き継ぎ", L"引継ぎ", L"送別会", L"塾", L"習い", L"教室", L"レッスン", L"スクール", L"クラブ"};
        for (auto w : kWork) if (s.find(w) != std::wstring::npos) { Replace(p, 1, L"辞"); return; }
    }

    // ---- 16: 到着|し|次第 read とうちゃくししだい lost its し
    void AsSoonAs() {
        const size_t p = _t.find(L"次第");
        if (p == std::wstring::npos || p < 2 || !IsKanji(_t[p - 1]) || _in.reading.find(L"ししだい") == std::wstring::npos) return;
        if (!Reads(p, 2, L"ししだい") || Reads(p, 2, L"しだい")) {
            // both readings are possible when the noun itself ends in し; then the model must know the noun
            size_t a = p;
            while (a > 0 && IsKanji(_t[a - 1])) --a;
            const std::wstring noun = _t.substr(a, p - a);
            const size_t e = _in.reading.find(L"ししだい");
            for (size_t s = 0; s < e; ++s) if (IsSahen(noun, _in.reading.substr(s, e - s))) { _t.insert(p, L"し"); _changed = true; return; }
            return;
        }
        _t.insert(p, L"し");
        _changed = true;
    }

    // ---- 32: a word with Kanji outside the jouyou table that also keeps a jouyou Kanji: the model's own mixed spelling
    void MixedWords() {
        for (size_t i = 0; i < _t.size(); ++i) {
            if (!IsKanji(_t[i])) continue;
            size_t j = i;
            bool out = false, in = false;
            while (j < _t.size() && IsKanji(_t[j])) { (_t[j] == L'々' || _in.jouyou(_t[j]) ? in : out) = true; ++j; }
            const wchar_t c0 = _t[i];
            if (out && in && std::wstring_view(L"伊咳炒").find(c0) == std::wstring_view::npos) {
                const std::wstring rd = ReadingOf(i, j - i);
                size_t tail = 0;
                while (j + tail < _t.size() && tail < 3 && IsHira(_t[j + tail])) ++tail;
                for (size_t k = 0; !rd.empty() && k <= tail; ++k) {
                    const std::wstring w = _t.substr(i, j - i + k), r = rd + _t.substr(j, k);
                    const std::wstring to = Mixed(w, r);
                    if (to.empty()) continue;
                    if (_alone && _t.size() == w.size()) break;
                    Replace(i, w.size(), to);
                    j = i + to.size();
                    break;
                }
            }
            i = j;
        }
    }
    std::wstring Mixed(const std::wstring& w, const std::wstring& rd) const {
        uint32_t cnt = 0;
        const AddyStatToken* toks = _in.dict.Lookup(rd, cnt);
        std::wstring best;
        int bc = INT_MAX;
        for (uint32_t a = 0; toks && a < cnt; ++a) {
            if (_in.dict.Surface(toks[a]) != w || _in.dict.GroupOf(toks[a].lid) == MappedStatDict::G_PROPER) continue;
            for (uint32_t q = 0; q < cnt; ++q) {
                if (toks[q].lid != toks[a].lid || (int)toks[q].cost >= bc || (int)toks[q].cost > (int)toks[a].cost + _in.mixGap) continue;
                const std::wstring_view s = _in.dict.Surface(toks[q]);
                bool ok = true, kanji = false;
                for (wchar_t c : s) {
                    if (IsHira(c)) continue;
                    if (IsKanji(c) && c != L'々' && _in.jouyou(c) && w.find(c) != std::wstring::npos) { kanji = true; continue; }
                    ok = false;
                    break;
                }
                if (!ok || !kanji) continue;
                best = std::wstring(s);
                bc = toks[q].cost;
            }
        }
        return best;
    }

    const Input& _in;
    std::wstring _t, _aligned;
    std::vector<uint64_t> _f, _b;
    uint64_t _have = 0;
    bool _changed = false, _alone = false;
};

inline bool Rewrite(const Input& in, std::wstring& out) { return Pass(in).Run(out); }

} // namespace nota1210
