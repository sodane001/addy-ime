#pragma once
// Addy IME v1.2.10 (ADDY_TUNE kata1210, a sum of bits, default all on, 0 = as v1.2.9): Katakana, Hiragana or Kanji by
// the KIND of word and by what the sentence is about. Used by DictionaryEngine::ApplyKata1210 (Convert, 7.11b).
//
//    1  names of wild animals, birds, insects, fish, trees and flowers are written in Katakana (熊 -> クマ, つばめ -> ツバメ,
//       金木犀 -> キンモクセイ); set phrases and compounds stay (すずめの涙, きつねうどん, かつお節).
//    2  animal names that sound like another word (シカ / 歯科, クモ / 雲, コイ / 恋, アリ / あり, ハチ / 八, アジ / 味, イカ / 以下):
//       the animal when the sentence speaks of nature, fishing or cooking it.
//    4  vegetables, fruit and garden flowers: Katakana when the sentence is about growing them (剪定, 株分け, 袋掛け, 人工授粉);
//       at the table and in the shop they stay as they are (玉ねぎ, きゅうり, いちご).
//    8  loanwords that sound like a native word (テンポ / 店舗, キット / きっと, フリマ / 降りま, ライン / LINE, パーセント / %).
//   16  household goods, parts of the body and other native nouns: not Katakana (ネジ -> ねじ, タンス -> たんす, アゴ -> あご).
//   32  mimetic words: busy バタバタする and sounds with ー (ピーピー) in Katakana; つるっと, ぱーっと, てきぱき in Hiragana.
//   64  Katakana words made of a particle or of another word (キャップ|トラベルを -> とラベルを, ナガ|時間 -> 長, ネル|1時間前 -> 寝る,
//       ソフト|長い -> 祖父と).
//  128  things in the house, the kitchen, the garden and outdoors that sound like another word (ほこり / 誇り, くじ / 九時, ひび / 日々,
//       ほうき / 放棄, はさみ / 挟み, あん / 案) or have a Kanji nobody writes (火傷, 氷柱, 灰汁); 内釜, 桜満開, 霜, 霧.
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <string>
#include <string_view>

namespace ksense {
using sv = std::wstring_view;

struct Input {
    const std::wstring& r;      // the clause's reading
    const std::wstring& t;      // its #1 text
    const std::wstring& left;   // text of the clauses before it
    const std::wstring& right;  // sentence-level text of the clauses after it
    const std::wstring& leftR;  // readings of the clauses before it, each closed by '|'
    const std::wstring& rightR; // readings of the clauses after it, each closed by '|'
    int bits;
};

inline bool IsH(wchar_t c) { return c >= 0x3041 && c <= 0x3096; }
inline bool IsK(wchar_t c) { return (c >= 0x30A1 && c <= 0x30F6) || c == 0x30FC; }
inline bool IsJ(wchar_t c) { return (c >= 0x4E00 && c <= 0x9FFF) || c == L'々'; }
inline std::wstring Kata(sv s) {
    std::wstring o(s);
    for (auto& c : o) if (c >= 0x3041 && c <= 0x3096) c = (wchar_t)(c + 0x60);
    return o;
}

// calls f(word) for every word of a '|'-separated list until it returns true
template <class F> inline bool Any(sv list, F f) {
    while (!list.empty()) {
        const size_t p = list.find(L'|');
        const sv w = list.substr(0, p);
        if (!w.empty() && f(w)) return true;
        if (p == sv::npos) break;
        list.remove_prefix(p + 1);
    }
    return false;
}
inline bool Has(sv s, sv list) { return Any(list, [&](sv w) { return s.find(w) != sv::npos; }); }
inline bool Starts(sv s, sv list) { return Any(list, [&](sv w) { return s.substr(0, w.size()) == w; }); }
inline bool Ends(sv s, sv list) { return Any(list, [&](sv w) { return s.size() >= w.size() && s.substr(s.size() - w.size()) == w; }); }
// Ends() for readings, which are closed by '|'
inline bool EndsR(sv s, sv list) {
    if (!s.empty() && s.back() == L'|') s.remove_suffix(1);
    return Ends(s, list);
}
inline bool Is(sv s, sv list) { return Any(list, [&](sv w) { return s == w; }); }

// Has() for topic words: one written in Hiragana only counts at the start of a clause or after a particle, a comma or
// another script (すが in 巣が, not in ですが). `s` is a text, or readings with '|' between the clauses.
inline bool Cue(sv s, sv list) {
    return Any(list, [&](sv w) {
        bool hira = true;
        for (wchar_t c : w) if (!IsH(c) && c != 0x30FC) hira = false;
        for (size_t p = s.find(w); p != sv::npos; p = s.find(w, p + 1)) {
            if (!hira || p == 0 || !IsH(s[p - 1]) || sv(L"のをがにでとはもやへ").find(s[p - 1]) != sv::npos) return true;
        }
        return false;
    });
}
// Kana that may follow a noun up to the end of the clause
inline bool IsParticles(sv s) {
    return s.empty() || Is(s, L"が|を|に|は|も|の|と|で|へ|や|か|だ|から|まで|より|だけ|など|なんか|なんて|って|だった|です|でした|には|にも|とは|とか|とも|では|でも|"
        L"のは|のが|のを|のも|のに|への|からの|との|での|などの|などが|などを|などに|などは|たち|たちが|たちの|たちは|たちを|たちに|たちも|"
        L"みたい|みたいな|みたいに|のような|のように|なら|ならば|だって|さえ|しか|ばかり|くらい|ぐらい|ね|よ|かな|かも|だよ|だね|だけど|"
        L"だけは|だけが|だけの|だけで|までは|までも|からは|よりも|よりは|さん|ちゃん|たちと|とかが|とかを|じゃ|じゃない|である|であり|"
        L"というのは|という|といった|といえば|ですが|ですね|ですか|ですよ|なのに|なのか|なので|にしか|としか|をも|って、");
}

// Where the word `w` stands in the clause and how the text writes it now.
struct Hit {
    size_t a = 0, e = 0; // span in the text
    size_t re = 0;       // its end in the reading
    size_t p = 0;        // its start in the reading
    int form = 0;        // 0 = Hiragana as typed, 1 = Katakana, 2 = one of the listed spellings
};

// `w` opens the clause or follows の (or a noun + と) in it, and the Kana around it stand in the text as typed.
inline bool Find(const Input& in, sv w, sv forms, Hit& h, bool inside = true) {
    const std::wstring& r = in.r;
    const std::wstring& t = in.t;
    const std::wstring kw = Kata(w);
    for (size_t p = r.find(w); p != std::wstring::npos; p = r.find(w, p + 1)) {
        if (p > 0 && (!inside || (sv(L"のと").find(r[p - 1]) == sv::npos && !(p == 4 && Starts(r, L"おおきな|ちいさな"))))) continue;
        const size_t re = p + w.size();
        for (size_t a = 0; a < t.size(); ++a) {
            if (p == 0 && a > 0) break;
            if (p > 0 && (a == 0 || t[a - 1] != r[p - 1])) continue;
            if (p > 0 && r[p - 1] == L'と') { // a noun + と (えびと|かに, えび|とかに)
                const wchar_t b = a >= 2 ? t[a - 2] : (p == 1 && !in.left.empty() ? in.left.back() : 0);
                if (!IsK(b) && !IsJ(b)) continue;
            }
            auto fits = [&](sv f, int kind) {
                if (f.empty() || t.compare(a, f.size(), f) != 0) return false;
                const size_t e = a + f.size();
                if (re == r.size()) { if (e != t.size()) return false; }
                else if (e >= t.size() || !(t[e] == r[re] || IsJ(t[e]) || IsK(t[e]))) return false;
                h.a = a; h.e = e; h.re = re; h.p = p; h.form = kind;
                return true;
            };
            if (Any(forms, [&](sv f) { return fits(f, 2); })) return true;
            if (fits(kw, 1) || fits(w, 0)) return true;
        }
    }
    return false;
}

// What follows the word in its own clause: a noun may stand here.
enum Tail { kBad = 0, kEnd, kParticle, kNo, kPredicate, kCompound };
inline Tail TailOf(const Input& in, const Hit& h) {
    const sv tr = sv(in.r).substr(h.re), tt = sv(in.t).substr(h.e);
    if (tr.empty()) return tt.empty() ? kEnd : kBad;
    if (tt == tr && IsParticles(tr)) return kParticle;
    if (tt.empty()) return kBad;
    if (tt[0] != tr[0]) {
        return Starts(tt, L"取り|対策|被害|駆除|退治|出没|目撃|捕獲|注意|花粉|観賞|鑑賞|並木|採り|捕り|採集|飼育|専門店|撃退|釣り") ? kCompound : kBad;
    }
    if (sv(L"のがをにはもとでやへ").find(tt[0]) == sv::npos) return kBad;
    const sv rest = tt.substr(1);
    if (tt[0] == L'の') return Starts(rest, L"まま") ? kBad : kNo;
    for (wchar_t c : rest) if (IsJ(c) || IsK(c)) return kPredicate;
    return Starts(rest, L"いる|いた|いて|いない|でた|でて|でる|きた|きて|くる") ? kPredicate : kBad;
}

// Text and reading of what comes after the word and its particle: the rest of the clause and `n` more clauses.
struct Next { std::wstring t, r; };
inline Next After(const Input& in, const Hit& h, int n) {
    Next x;
    sv tr = sv(in.r).substr(h.re), tt = sv(in.t).substr(h.e);
    if (!tr.empty() && !tt.empty() && tr[0] == tt[0] && sv(L"のがをにはもとでやへ").find(tr[0]) != sv::npos) {
        tr.remove_prefix(1);
        tt.remove_prefix(1);
    }
    x.t = std::wstring(tt);
    x.r = std::wstring(tr);
    // the texts of the next clauses are not cut in Input::right: as many characters as their readings are enough
    size_t p = 0, len = 0;
    for (int k = 0; k < n && p < in.rightR.size(); ++k) {
        const size_t q = in.rightR.find(L'|', p);
        const std::wstring c = in.rightR.substr(p, q == std::wstring::npos ? q : q - p);
        x.r += L'|';
        x.r += c;
        len += c.size();
        if (q == std::wstring::npos) break;
        p = q + 1;
    }
    x.t += in.right.substr(0, len);
    return x;
}

// "X が / も / は ... いる": the subject lives (雲 and 恋 do not いる). いる after a て form is only an auxiliary.
inline bool Lives(const Input& in, const Hit& h) {
    const sv tr = sv(in.r).substr(h.re);
    if (tr.empty() || sv(L"がはもの").find(tr[0]) == sv::npos) return false;
    if (Starts(tr.substr(1), L"いた|いる|いて|いない")) return true;
    if (tr.size() > 1) return false;
    size_t p = 0;
    wchar_t last = tr[0];
    for (int k = 0; k < 4 && p < in.rightR.size(); ++k) {
        size_t q = in.rightR.find(L'|', p);
        if (q == std::wstring::npos) q = in.rightR.size();
        const sv c = sv(in.rightR).substr(p, q - p);
        if (c == L"、" || c == L"。") break;
        if (last != L'て' && last != L'で' && Starts(c, L"いる|いた|いて|います|いました|いない|いなく|いっぱいい|たくさんい") && !Starts(c, L"いたい|いたみ|いたく|いたかっ|いため")) return true;
        if (!c.empty()) last = c.back();
        p = q + 1;
    }
    return false;
}

// アジを|二匹, ハエが|一匹, 三匹の|アリ
inline bool Counted(const Input& in, const Next& nx) {
    constexpr sv kR = L"いっぴき|にひき|さんびき|よんひき|ごひき|ろっぴき|ななひき|はっぴき|きゅうひき|じゅっぴき|すうひき|なんびき";
    constexpr sv kT = L"一匹|二匹|三匹|四匹|五匹|六匹|七匹|八匹|九匹|十匹|数匹|何匹|1匹|2匹|3匹|4匹|5匹";
    return Cue(nx.r, kR) || Has(nx.t, kT) || Ends(in.left, L"匹の");
}

// The word may start here: nothing before it, a particle or a comma; `loose` also the end of a verb, an adjective or
// an adverb (釣った|アジ, 大きい|カニ, 初めて|アジ). Never right behind a Kanji or Katakana noun.
inline bool LeftFree(const Input& in, const Hit& h, bool loose = false) {
    if (h.p > 0 || in.left.empty()) return true;
    return sv(L"のとやにでをはがもかへな、。！？!?「（・　 ").find(in.left.back()) != sv::npos ||
           (loose && sv(L"てたるいうくすむぶんりだらけ").find(in.left.back()) != sv::npos);
}

// 1. Names that only ever mean the living thing (when written in Kana or in their own Kanji).
//    reading, own Kanji, Katakana (empty = the reading in Katakana), what must not follow in the text
struct Wild { sv r, forms, to, not_; bool own = false; }; // own: only its Kanji spelling is changed (さる = 去る, かれい = 華麗)
inline constexpr Wild kWild[] = {
    // mammals
    {L"くま", L"熊", L"", L"の子はち|のプー|のぷー|本|野"}, {L"いのしし", L"猪", L"", L"年"}, {L"たぬき", L"狸", L"", L"寝"}, {L"きつね", L"狐", L"", L"の嫁|のよめ|色"},
    {L"うさぎ", L"兎|兔", L"", L"年|小屋|跳"}, {L"もぐら", L"土竜", L"", L""}, {L"ねずみ", L"鼠", L"", L"年|色|算|講"}, {L"こうもり", L"蝙蝠", L"", L"傘"},
    {L"いたち", L"鼬", L"", L""}, {L"むささび", L"", L"", L""}, {L"はくびしん", L"白鼻芯", L"", L""}, {L"あらいぐま", L"洗い熊|アライ熊", L"", L""},
    {L"おおかみ", L"狼", L"", L"少年"}, {L"かもしか", L"羚羊", L"", L""}, {L"らくだ", L"駱駝", L"", L""}, {L"くじら", L"鯨", L"", L""}, {L"あざらし", L"海豹", L"", L""},
    {L"りす", L"栗鼠", L"", L""}, {L"きりん", L"麒麟", L"", L""}, {L"はりねずみ", L"針鼠", L"", L""}, {L"やまねこ", L"", L"ヤマネコ", L""}, {L"かわうそ", L"川獺", L"", L""},
    {L"ひぐま", L"羆|ヒ熊", L"", L""}, {L"しろくま", L"白熊|白くま", L"", L""}, {L"つきのわぐま", L"月輪熊|月の輪熊", L"", L""}, {L"さる", L"猿", L"", L"も木|もき|回し|の手", true},
    // birds
    {L"すずめ", L"雀", L"", L"の涙|のなみだ|百まで|のお宿|のおやど"}, {L"つばめ", L"燕", L"", L"返し"}, {L"からす", L"烏|鴉", L"", L"口"}, {L"はと", L"鳩", L"", L"時計|胸"},
    {L"ふくろう", L"梟", L"", L""}, {L"うぐいす", L"鶯", L"", L"色|嬢|餅"}, {L"ひよどり", L"鵯", L"", L""}, {L"むくどり", L"椋鳥", L"", L""}, {L"ひばり", L"雲雀", L"", L"が丘"},
    {L"かもめ", L"鴎|鷗", L"", L"食堂"}, {L"かわせみ", L"翡翠|川蝉", L"", L""}, {L"きつつき", L"啄木鳥", L"", L""}, {L"せきれい", L"鶺鴒", L"", L""}, {L"くじゃく", L"孔雀", L"", L"明王"},
    {L"ほととぎす", L"時鳥|不如帰|杜鵑", L"", L""}, {L"にわとり", L"鶏", L"", L""}, {L"あひる", L"家鴨", L"", L""}, {L"しじゅうから", L"四十雀", L"", L""}, {L"みみずく", L"木菟", L"", L""},
    {L"とんび", L"鳶", L"", L"が鷹|がたか"},
    // reptiles, amphibians
    {L"かめ", L"亀", L"", L"の甲より|のこうより|山|井|田"}, {L"へび", L"蛇", L"", L"年|座|に睨|ににら"}, {L"とかげ", L"蜥蜴", L"", L""}, {L"やもり", L"守宮|家守", L"", L""}, {L"いもり", L"井守", L"", L""},
    {L"おたまじゃくし", L"お玉杓子|御玉杓子", L"", L""}, {L"まむし", L"蝮", L"", L""}, {L"すっぽん", L"鼈", L"", L""}, {L"あまがえる", L"雨蛙|アマ蛙", L"", L""}, {L"ひきがえる", L"蟇蛙|ヒキ蛙", L"", L""},
    // insects and other small creatures
    {L"せみ", L"蝉|蟬", L"", L""}, {L"とんぼ", L"蜻蛉", L"", L"返り|玉"}, {L"てんとうむし", L"てんとう虫|天道虫|テントウ虫", L"", L""}, {L"だんごむし", L"団子虫|だんご虫|ダンゴ虫", L"", L""},
    {L"くわがた", L"鍬形", L"", L""}, {L"かぶとむし", L"兜虫|甲虫|カブト虫|かぶと虫", L"", L""}, {L"ばった", L"飛蝗", L"", L""}, {L"こおろぎ", L"蟋蟀", L"", L""}, {L"かまきり", L"蟷螂", L"", L""},
    {L"ごきぶり", L"", L"", L""}, {L"あぶらむし", L"油虫|アブラ虫", L"", L""}, {L"かいがらむし", L"貝殻虫|カイガラ虫", L"", L""}, {L"しろあり", L"白蟻|シロ蟻", L"", L""},
    {L"みつばち", L"蜜蜂|ミツ蜂|蜜ばち", L"", L""}, {L"すずめばち", L"雀蜂|スズメ蜂|すずめ蜂", L"", L""}, {L"あしながばち", L"足長蜂|アシナガ蜂|足長ばち", L"", L""}, {L"くまばち", L"熊蜂|クマ蜂", L"", L""},
    {L"むかで", L"百足", L"", L""}, {L"みみず", L"蚯蚓", L"", L"腫|ばれ"}, {L"なめくじ", L"蛞蝓", L"", L""}, {L"かたつむり", L"蝸牛", L"", L""}, {L"こばえ", L"小蝿|小蠅|小バエ|小ばえ", L"", L""},
    {L"ひぐらし", L"蜩", L"", L""}, {L"あめんぼ", L"水黽|飴坊", L"", L""}, {L"きりぎりす", L"螽斯", L"", L""}, {L"かなぶん", L"", L"", L""}, {L"こがねむし", L"黄金虫|コガネ虫", L"", L""},
    {L"かみきりむし", L"髪切虫|髪切り虫|カミキリ虫", L"", L""}, {L"あげはちょう", L"揚羽蝶|アゲハ蝶", L"", L""}, {L"もんしろちょう", L"紋白蝶|モンシロ蝶", L"", L""}, {L"しらみ", L"虱", L"", L""},
    {L"ざりがに", L"蝲蛄|ザリ蟹", L"", L""}, {L"やどかり", L"宿借り|宿借|寄居虫", L"", L""},
    // fish and seafood
    {L"まぐろ", L"鮪", L"", L"漁船"}, {L"えび", L"海老|蝦", L"", L"名|反|の天"}, {L"かに", L"蟹", L"", L"座|工船|玉|について|についての|によって|に関|にかん|にかかわ"}, {L"かつお", L"鰹", L"", L"節|だし|出汁"}, {L"うに", L"雲丹|海胆", L"", L""},
    {L"くらげ", L"海月|水母", L"", L""}, {L"めだか", L"目高", L"", L""}, {L"やまめ", L"山女魚|山女", L"", L""}, {L"いわな", L"岩魚", L"", L""}, {L"にじます", L"虹鱒|ニジ鱒", L"", L""},
    {L"なまず", L"鯰", L"", L""}, {L"ふな", L"鮒", L"", L"ずし|寿司|歌"}, {L"ふぐ", L"河豚", L"", L""}, {L"ひらめ", L"平目|鮃", L"", L""}, {L"かれい", L"鰈", L"", L"", true}, {L"くろだい", L"黒鯛", L"", L""},
    {L"まだい", L"真鯛", L"", L""}, {L"たちうお", L"太刀魚", L"", L""}, {L"めばる", L"眼張", L"", L""}, {L"かさご", L"笠子", L"", L""}, {L"ほたて", L"帆立|帆立て", L"", L"貝"}, {L"さざえ", L"栄螺", L"", L""},
    {L"あわび", L"鮑", L"", L""}, {L"なまこ", L"海鼠", L"", L""}, {L"いそぎんちゃく", L"磯巾着", L"", L""}, {L"まだこ", L"真蛸|真ダコ", L"", L""}, {L"ほたるいか", L"蛍烏賊|蛍いか|ほたるイカ|蛍イカ", L"", L""},
    {L"ずわいがに", L"ズワイ蟹|ずわい蟹|ズワイガ二", L"", L""}, {L"たらばがに", L"タラバ蟹|鱈場蟹|たらば蟹", L"", L""}, {L"はまち", L"魬", L"", L""}, {L"かんぱち", L"間八", L"", L""}, {L"さめ", L"鮫", L"", L"肌", true},
    // trees and flowers
    {L"きんもくせい", L"金木犀", L"", L""}, {L"かえで", L"楓", L"", L"さん|ちゃん|くん|君"}, {L"いちょう", L"銀杏|公孫樹|鴨脚樹", L"", L"切|ぎり"}, {L"けやき", L"欅", L"", L"坂"}, {L"ひのき", L"檜|桧", L"", L"舞台|風呂"},
    {L"さざんか", L"山茶花", L"", L""}, {L"つつじ", L"躑躅", L"", L"ヶ丘|が丘"}, {L"すすき", L"薄|芒", L"", L"野|ので|のに|のへ|のから|のまで"}, {L"たんぽぽ", L"蒲公英", L"", L""}, {L"すずらん", L"鈴蘭", L"", L"通り"},
    {L"ゆり", L"百合", L"", L"さん|ちゃん|子|ちゃん|作品|漫画|好き", true}, {L"はなみずき", L"花水木", L"", L""}, {L"さるすべり", L"百日紅", L"", L""}, {L"くちなし", L"梔子|口無し", L"", L""}, {L"あざみ", L"薊", L"", L"野"}, {L"しろつめくさ", L"白詰草", L"", L""}, {L"どくだみ", L"", L"", L"茶"},
    {L"へちま", L"糸瓜", L"", L""}, {L"しゃくやく", L"芍薬", L"", L""}, {L"もくれん", L"木蓮", L"", L""}, {L"ほうせんか", L"鳳仙花", L"", L""}, {L"ぶな", L"橅|山毛欅", L"", L"しめじ"}, {L"くぬぎ", L"櫟|椚", L"", L""},
    {L"しゃくなげ", L"石楠花|石南花", L"", L""}, {L"じんちょうげ", L"沈丁花", L"", L""}, {L"ばら", L"薔薇", L"", L"肉|寿司|ずし|売|つき|つく"},
};

// 2. Names that sound like another word. The animal when `next` (the clause after it), `any` (the sentence) or Lives()
//    says so and `neg` does not occur; with `own` spellings (蜂) the engine has decided already.
struct Homo {
    sv r, forms, own, to;  // reading, other spellings it may have now, its own Kanji, what it becomes (empty = Katakana)
    sv tails;              // the particles it needs
    sv next, any, neg;
    uint8_t flags;         // 1: Lives() is enough; 2: LeftFree() needed for every spelling; 4: need `next` or `any` for `own` too;
                           // 8: counted with 匹 (アジを|二匹, 一匹の|ハエ) is enough
};
inline constexpr Homo kHomo[] = {
    {L"しか", L"歯科", L"鹿", L"鹿", L"がをにのはもとで", L"", L"奈良|なら|宮島|みやじま|春日大社|かすがたいしゃ|せんべい|神の使い|かみのつかい|神社|じんじゃ",
     L"予約|よやく|検診|健診|けんしん|治療|ちりょう|医院|いいん|虫歯|むしば|矯正|きょうせい|麻酔|ますい|受診|じゅしん|歯が|はが|はを|保険|ほけん|衛生|えいせい|技工|ぎこう", 1 | 2 | 8},
    {L"しか", L"歯科", L"鹿", L"", L"がをにのはもとでや", L"目撃|もくげき|出没|しゅつぼつ|群れ|むれ|足跡|あしあと|鳴き声|なきごえ|角|つの|食害|しょくがい|被害|ひがい|肉|駆除|くじょ|捕獲|ほかく",
     L"道路|どうろ|飛び出|とびだ|畑|はたけ|農作物|のうさくもつ|食害|しょくがい|山道|やまみち|山で|やまで|山に|やまに|森|もりで|もりの|もりに|林道|りんどう|野生|やせい|ぶつか|衝突|しょうとつ|獣|けもの|猟|ジビエ|じびえ|動物|どうぶつ|餌を|えさを|柵|さくを|"
     L"高原|こうげん|国立公園|こくりつこうえん|子鹿|こじか|イノシシ|いのしし|熊|くまや|くまと|クマ|群れ|むれ|車には|くるまには",
     L"予約|よやく|検診|健診|けんしん|治療|ちりょう|医院|いいん|虫歯|むしば|矯正|きょうせい|麻酔|ますい|受診|じゅしん|歯が|はが|はを|保険|ほけん|衛生|えいせい|技工|ぎこう", 1 | 2 | 8},
    {L"くも", L"雲|組も|汲も|曇", L"蜘蛛", L"", L"がをにのはもとでや", L"巣が|すが|巣を|すを|巣に|すに|巣だら|糸|いとを|苦手|にがて|嫌い|きらい|怖|こわ|大嫌|だいきら",
     L"昆虫|こんちゅう|糸を|いとを|いとで|足が八|あしがはち|足は八|あしははち|退治|たいじ|刺さ|さされ|噛ま|かまれ|部屋に|へやに|壁に|かべに|天井に|てんじょうに|風呂|ふろ|トイレに|といれに|玄関に|げんかんに|ベランダに|べらんだに|車内|しゃない|這っ|捕まえ|つかまえ|殺虫|さっちゅう|虫|むしが|むしを|逃が|にがし|にがす|ほうきで|掃除機|ティッシュ",
     L"空|そら|雨|あめ|晴|はれ|星|ほしが|月|太陽|たいよう|山頂|さんちょう|飛行機|ひこうき|天気|てんき|曇|くもり|浮か|うか|流れ|ながれ|雷|かみなり|夕|ゆうや|風|かぜ|形|かたち|白い|しろい|入道|にゅうどう|氷|こおり|水の|みずの|水蒸気|富士|ふじさん|地上|ちじょう|景色|けしき|写真|しゃしん", 1 | 2 | 8},
    {L"こい", L"恋|濃い|来い|故意", L"鯉", L"", L"がをにのはもとや", L"餌|えさを|寄って|よって|よってき|跳ね|はねた|はねる",
     L"釣り|つり|釣っ|つった|つって|つれた|つれて|釣れ|池|いけの|いけに|いけで|川で|かわで|川に|かわに|餌を|えさを|泳|およ|水槽|すいそう|竿|さおを|さおに|網で|あみで|ルアー|るあー|錦鯉|にしきごい|フナ|ふなと|ふなや|ナマズ|なまず|淡水|たんすい",
     L"恋愛|れんあい|落ち|おち|彼|かれ|人生|じんせい|初|はつ|片思|かたおも|失恋|しつれん|物語|ものがたり|ドラマ|どらま|歌|うた|告白|こくはく|をして|話|はなし|相手|あいて|悩|なや|小説|しょうせつ|映画|えいが|味|あじ|のぼり", 1 | 2 | 8},
    {L"あり", L"有り|在り|有", L"蟻", L"", L"がをにのはもと", L"行列|ぎょうれつ|巣|すを|すが|すに|群れ|むれ|退治|たいじ|駆除|くじょ|列|れつ",
     L"行列|ぎょうれつ|たかって|たかる|たかり|群が|むらが|刺され|さされ|噛ま|かまれ|退治|たいじ|昆虫|こんちゅう|砂糖|さとうに|女王|じょおう|這っ|運んで|はこんで|侵入|しんにゅう|入り込|はいりこ|台所に|だいどころに|駆除|くじょ|殺虫|さっちゅう|踏ま|キリギリス|きりぎりす|アブラムシ|あぶらむし|虫",
     L"可能|かのう|条件|じょうけん|予定|よてい|経験|けいけん|料金|手当", 1 | 2 | 8},
    {L"かも", L"", L"鴨", L"", L"がをにのとや", L"",
     L"池|いけの|いけに|いけで|川|かわに|かわで|鳥|とりが|泳|およ|親子|おやこ|湖|みずうみ|飛ん|とんで|餌を|えさを|渡って|わたって|群れ|むれ|田んぼ|たんぼ|水辺|みずべ|ひな|白鳥|はくちょう|冬|ふゆに|引っ越し|行列|ぎょうれつ|公園|こうえんの|こうえんに|かわい",
     L"鍋|なべ|肉|にくを|ロース|ろーす|そば|蕎麦|せいろ|川の|かもがわ|コンフィ|南蛮", 1 | 2},
    {L"はち", L"八", L"蜂", L"", L"がをにのはもとや", L"巣|すを|すが|すに|針|はりが|群れ|むれ|毒|どくが|怖|こわ",
     L"刺され|さされ|刺し|さして|巣を|すを|巣が|蜜を|みつを|駆除|くじょ|飛んで|とんで|飛び回|とびまわ|昆虫|こんちゅう|虫|毒針|どくばり|黒い服|くろいふく|退治|たいじ|襲|おそわ|羽音|はおと|女王|じょおう|花粉|かふん|仲間|なかま",
     L"鉢|はちうえ|植え|うえか|うえた|時に|じに|水やり|みずやり|公|こうまえ", 1 | 2 | 8},
    {L"ちょう", L"朝|町|腸|長|兆|庁|超", L"蝶", L"", L"がをにのはもや", L"標本|ひょうほん|幼虫|ようちゅう|羽化|うか|羽|はねが|はねの|卵|たまごを",
     L"幼虫|ようちゅう|さなぎ|成虫|せいちゅう|羽化|うかした|うかする|昆虫|こんちゅう|虫取|むしと|標本|ひょうほん|舞って|まっている|まっていた|ひらひら|飛ん|とんで|飛び回|とびまわ|蜜を|みつを|花畑|はなばたけ|花に|はなに|花の|はなの|花から|はなから|捕まえ|つかまえ|採集|さいしゅう|止まっ|とまって",
     L"役場|やくば|住民|じゅうみん|議会|ぎかい|商店|しょうてん|人口|じんこう|内視鏡|ないしきょう|便秘|べんぴ|お腹|おなか|整え|ととのえ|検査|けんさ|調子|ちょうし|内環境|会社|かいしゃ", 1 | 2 | 8},
    {L"あじ", L"味", L"鯵|鰺", L"", L"がをのはもとや",
     L"釣|つれ|つって|つった|つり|大漁|たいりょう|三枚|さんまい|開き|ひらき|塩焼|しおやき|南蛮|なんばん|刺身|さしみ|たたき|干物|ひもの|フライ|ふらい|群れ|むれ|なめろう|さばい|さばき|さばく|捌|一匹|二匹|三匹|四匹|五匹|数匹|何匹|十匹|いっぴき|にひき|さんびき|すうひき|じゅっぴき|内臓|ないぞう|ぜいご",
     L"堤防|ていぼう|防波堤|ぼうはてい|サビキ|さびき|海釣り|うみづり|船釣り|ふなづり|釣り場|つりば|漁港|ぎょこう", L"する|しない|しみ|染み|薄|うす|濃|こい|が落|がおち|変わ|かわ|付け|つけ|分か|わか", 2},
    {L"いか", L"以下|異化|医科", L"烏賊", L"", L"をの",
     L"刺身|さしみ|さばい|さばき|さばく|捌|釣|つった|つって|つり|焼い|やいた|やいて|焼き|炒め|いため|揚げ|あげた|あげて|天ぷら|てんぷら|フライ|ふらい|塩辛|しおから|墨|すみ|げそ|ゲソ|わたを|煮物|にもの|煮付|につけ|酢の物|すのもの|マリネ|まりね|干し|ほした|一夜干|いちやぼし|足|あしを|唐揚|からあげ|姿焼|すがたやき|群れ|むれ|漁|りょうが|茹で|ゆでた|ゆでて|皮|かわを|吸盤|きゅうばん",
     L"", L"手順|てじゅん|材料|ざいりょう|とおり|通り|方法|ほうほう|場合|ばあい|内容|ないよう|順|じゅん|条件|じょうけん|点|リンク|りんく|図|表", 2 | 8},
    {L"いか", L"以下|異化|医科", L"烏賊", L"", L"とやがはも",
     L"大根|だいこん|里芋|さといも|里いも|きゅうり|わけぎ|セロリ|せろり|トマト|とまと|アスパラ|あすぱら|エビ|えびの|えびを|えびと|タコ|たこの|たこを|ホタテ|ほたて|貝|かいの|野菜|やさい|玉ねぎ|たまねぎ|キムチ|きむち|しょうが|釣れ|つれた|つれて|大漁|たいりょう|泳|およい",
     L"", L"同じ|おなじ|なる|する|して|パーセント|ぱーせんと", 2 | 8},
    {L"いか", L"以下|異化|医科", L"烏賊", L"", L"のをとやがはも", L"", L"エビと|えびと|エビや|えびや|タコと|たこと|タコや|たこや|ホタテと|ほたてと|ホタテや|ほたてや|マグロと|まぐろと|マグロや|まぐろや|サーモンと|さーもんと", L"場合|ばあい|内容|ないよう", 2},
    {L"たこ", L"凧|多孔|他校", L"蛸|章魚", L"", L"がをのはもとや",
     L"心臓|しんぞう|足|あし|吸盤|きゅうばん|刺身|さしみ|酢の物|すのもの|唐揚|からあげ|墨|すみを|頭|あたま|腕|うで|マリネ|まりね|カルパッチョ|かるぱっちょ|ぶつ|群れ|むれ|卵|たまご|天ぷら|てんぷら|釣|つれ|つった|つって|茹で|ゆで|捕ま|つかま|さばい|さばき|泳|およ|柔らか|やわらか|賢|かしこ|知能|ちのう|炊き込|たきこ|薄切|うすぎり",
     L"水族館|すいぞくかん|海で|うみで|海の|うみの|イカ|いかと|いかや|壺|つぼ|生き物|いきもの|明石|あかし", L"揚げを|あげを|揚げに|あげに|飛ば|とばし|正月|しょうがつ|できた|できて|糸|いとで|焼き|やき|ペンだこ|靴|くつ", 1 | 2 | 8},
    {L"かき", L"下記|夏季|夏期|火気|花器|花卉|書き|柿|牡蠣|牡蛎", L"", L"", L"がをのはもに",
     L"フライ|ふらい|殻|からを|控え|ひかえ|あたっ|当たっ|養殖|ようしょく|土手鍋|どてなべ|オイル|おいる|旨煮|佃煮|つくだに|酒蒸|さかむし",
     L"ノロ|のろうい|食中毒|しょくちゅうどく|胃腸炎|いちょうえん|殻付|からつき|生の|なまの|広島|ひろしま|養殖|ようしょく|小屋で|ごやで|加熱|かねつ|牡蠣|ポン酢|ぽんず|貝類|かいるい|二枚貝|にまいがい|海鮮|かいせん|松島|まつしま|三陸|さんりく|磯|いその",
     L"参照|さんしょう|確認|かくにん|ご覧|ごらん|通り|とおり|記入|きにゅう|URL|内容|ないよう|日程|にってい|場所|ばしょ|問い合わせ|といあわせ|連絡先|れんらくさき|木に|きに|木の|きの|渋|しぶ|厳禁|げんきん|注意|ちゅうい|休業|きゅうぎょう|休暇|きゅうか|むいて|むく|干し", 2},
    {L"かき", L"下記|夏季|夏期|火気|花器|花卉|書き", L"", L"カキ", L"がをのはも", L"旬は|しゅんは|旬が|しゅんが|食べ|たべ", L"冬|ふゆ|海|うみ|鍋|なべ|牡蠣", L"むいて|むく|木|きの|きに|期間|きかん|休|秋|あき", 2},
    {L"かき", L"下記|夏季|夏期|火気|花器|花卉|書き", L"", L"柿", L"がをのはも",
     L"食べ|たべ|むいて|むいた|むく|旬|しゅんは|実が|みが|実を|甘|あま|熟|じゅく|収穫|しゅうかく|色づ|いろづ|木に|木が|木を|きに|きが|きを|種|たねを|たねが|皮|かわを|渋|しぶ|干し|ほし|落ち|おち|もらっ|いただ|届|とど|採|切っ|きって",
     L"", L"参照|さんしょう|確認|かくにん|ご覧|ごらん|通り|とおり|記入|きにゅう|場所|ばしょ|連絡|れんらく|書類|しょるい|住所|じゅうしょ|期間|きかん", 2},
    {L"さけ", L"酒|避け|裂け|さけ|鮭", L"", L"", L"がをのはもとや", L"川を|かわを|遡|そじょう|産卵|さんらん|溯|ふるさとの川|稚魚|ちぎょ", L"遡上|そじょう|産卵|さんらん|稚魚|ちぎょ|定置網|ていちあみ", L"飲|のん|のむ|酔|切り身|きりみ", 2},
    {L"さけ", L"酒|避け|裂け|さけ", L"鮭", L"鮭", L"がをのはもとや",
     L"切り身|きりみ|切身|塩焼|しおやき|ホイル|ほいる|ムニエル|むにえる|皮|かわを|かわが|骨|ほねを|ほねが|おにぎり|フレーク|ふれーく|ハラス|はらす|西京|さいきょう|味噌漬|みそづけ|南蛮|なんばん|ソテー|そてー|粕漬|かすづけ|幽庵|水煮|みずに|ほぐ|焼い|やいて|やいた|焼き|やき", L"おにぎりの具|おにぎりのぐ|グリルで|ぐりるで|朝食の|ちょうしょくの",
     L"飲|のん|のむ|のみ|酔|よっ|ビール|びーる|つまみ|肴", 2 | 4},
    {L"たい", L"対|隊|体|帯|台|他意|度", L"鯛", L"鯛", L"のを", L"刺身|さしみ|塩焼|しおやき|お頭|おかしら|尾頭|あら汁|あらじる|うろこ|ウロコ|昆布締|こぶじめ|煮付|につけ|さばい|さばき|さばく|捌|湯引", L"", L"", 2 | 8},
    {L"たい", L"対|隊|体|帯|台|他意|度", L"鯛", L"", L"がをはも", L"釣|つれた|つれて|つれる|つった|つって|つり", L"堤防|ていぼう|防波堤|ぼうはてい|海釣り|うみづり|船釣り|ふなづり|釣り場|つりば", L"", 2},
    {L"さば", L"鯖", L"", L"", L"がをのは", L"大漁|たいりょう|釣|つれた|つれて|つった|つって|群れ|むれ|回遊|かいゆう", L"堤防|ていぼう|防波堤|ぼうはてい|漁港|ぎょこう", L"", 2 | 8},
    {L"いわし", L"鰯", L"", L"", L"がをのは", L"大漁|たいりょう|釣|つれた|つれて|つった|つって|群れ|むれ|回遊|かいゆう|トルネード|とるねーど|大群|たいぐん", L"堤防|ていぼう|防波堤|ぼうはてい|漁港|ぎょこう|水族館|すいぞくかん|地引き|じびき", L"", 2 | 8},
    {L"ぶり", L"鰤|振り", L"", L"", L"がをのは", L"大漁|たいりょう|釣|つれた|つれて|つった|つって|群れ|むれ|養殖|ようしょく", L"漁港|ぎょこう|定置網|ていちあみ", L"", 2},
    {L"かれい", L"華麗|加齢|家令", L"鰈", L"", L"がをのはもと", L"煮付|煮つけ|につけ|唐揚|からあげ|刺身|さしみ|釣|つれた|つれて|つった|つって|つり|ムニエル|むにえる|干物|ひもの|切り身|きりみ|塩焼|しおやき|フライ|ふらい|えんがわ",
     L"堤防|ていぼう|防波堤|ぼうはてい|海釣り|うみづり|船釣り|ふなづり|釣り場|つりば|投げ釣り|なげづり|ヒラメと|ひらめと|ヒラメや|ひらめや", L"", 2 | 8},
    {L"どじょう", L"土壌", L"泥鰌|鰌", L"", L"がをのはも", L"すくい|すくっ|すくう|捕まえ|つかまえ|つかみ|泳|およ|飼|かって|ひげ|鍋", L"用水路|ようすいろ|水槽|すいそう|メダカ|めだか|ザリガニ|ざりがに", L"改良|かいりょう|汚染|おせん|成分|せいぶん", 1 | 2 | 8},
    {L"あゆ", L"歩|鮎", L"", L"", L"がをのは", L"釣|つれた|つれて|つった|つって|つり|遡上|そじょう|放流|ほうりゅう|泳|およ", L"川釣り|かわづり|渓流|けいりゅう|清流|せいりゅう", L"", 2 | 8},
    {L"かえる", L"帰る|変える|替える|換える|返る|買える|飼える|代える", L"蛙", L"", L"がをにの",
     L"鳴|なき|ないて|なく|合唱|がっしょう|跳|とびは|とびだ|飛び出|飛び跳|卵|たまご|王子|おうじ|捕まえ|つかまえ|見つけ|みつけ|潜|這|苦手|にがて|嫌い|きらい|怖|こわ",
     L"田んぼで|たんぼで|おたまじゃくし|オタマジャクシ|鳴き声|なきごえ|合唱|がっしょう|虫|昆虫|こんちゅう|ヘビ|へびが|へびは|へびに", L"電車|でんしゃ|帰る前|まえに|実家|じっか|日に|ひに", 1 | 2 | 8},
    {L"はえ", L"生え|映え|栄え|這え", L"蠅|蝿", L"", L"がをにのはもや",
     L"たかっ|たかる|たかり|飛び回|とびまわ|飛んで|とんで|入ってき|はいってき|うるさ|止まっ|とまって|叩|たたい|退治|たいじ|発生|はっせい|寄って|よってく|卵|たまご|幼虫|ようちゅう|嫌い|きらい",
     L"生ごみ|なまごみ|生ゴミ|ハエたたき|はえたたき|殺虫|さっちゅう|コバエ|こばえ|食中毒", L"毛|けが|けの|歯|はが|草|くさが|芽|めが|根|ねが|髪|かみの|ひげ|カビ|かびが|写真|しゃしん|SNS|インスタ", 1 | 2 | 8},
    {L"のみ", L"飲み|呑み|ノミ", L"蚤", L"", L"がをにのはもと", L"駆除|くじょ|薬|くすりを|刺され|さされ|卵|たまご|退治|たいじ|予防|よぼう|跳|とりの|取り|とり|対策|たいさく",
     L"駆除|くじょ|刺され|さされ|かゆ|ダニ|だにや|だにと|犬に|いぬに|猫に|ねこに|ペット|ぺっと", L"飲ん|のんだ|酒|ビール|会|かい", 2 | 8},
    {L"いるか", L"居るか|要るか|いるか", L"海豚", L"", L"がをにのはもとや", L"ショー|しょー|群れ|むれ|泳|およ|ジャンプ|じゃんぷ|調教|ちょうきょう|触|さわ|芸|げいを",
     L"水族館|すいぞくかん|海で|うみで|海に|うみに|船から|ふねから|クジラ|くじら|沖|おきで|おきに", L"誰|だれ|どうか|必要|ひつよう|分から|わから|知ら|しら", 2},
    {L"すぎ", L"杉|過ぎ", L"", L"", L"のやなとがは", L"花粉|かふん", L"花粉|かふん|アレルギー|あれるぎー", L"並木|なみき|検査|けんさ|時|じかん|歳", 2},
    {L"ひとで", L"人手|人出|人で", L"海星", L"", L"がをにのは", L"", L"海で|うみで|海の|うみの|磯|いそで|いその|水族館|すいぞくかん|潮だまり|しおだまり|サンゴ|さんご|ウニ|うにや|うにと", L"足り|たり|不足|ぶそく|混|こんで|賑", 2},
    {L"ぞう", L"像|増|蔵|造", L"象", L"", L"がをにのはもと", L"鼻|はなが|はなは|耳|みみが|群れ|むれ|餌|えさを|足|あしは|背中|せなかに|赤ちゃん|あかちゃん|親子|おやこ",
     L"動物園|どうぶつえん|サファリ|さふぁり|アフリカ|あふりか|インド|いんど|タイの|密猟|みつりょう|キリン|きりん|ライオン|らいおん", L"雪|ゆき|石|銅|どうぞう|どうの|仏|ぶつ|台座|だいざ|結ぶ|むすぶ|現象|げんしょう|印象|いんしょう", 1 | 2},
    {L"とら", L"取ら|撮ら|虎", L"", L"", L"がをにのはも", L"檻|おりの|縞|しま|赤ちゃん|あかちゃん|牙|きば|狩|かり", L"動物園|どうぶつえん|サファリ|さふぁり|絶滅|ぜつめつ|密猟|みつりょう|ライオン|らいおん", L"阪神|はんしん|年", 2},
    {L"わに", L"輪に|和に", L"鰐", L"", L"がをのはも", L"", L"動物園|どうぶつえん|川|かわに|口を|くちを|歯|沼|ぬま|革|噛|かま", L"", 1 | 2 | 8},
    {L"めじろ", L"目白|眼白", L"", L"", L"がをにのはもや", L"鳴|なき|ないて|さえず|群れ|むれ|巣|すを|つがい", L"梅|うめの|うめに|桜|さくらの|さくらに|鳥|とりが|枝|えだに|蜜|みつを|庭|にわに|にわの|みかん|スズメ|すずめ|ウグイス|うぐいす|野鳥|やちょう",
     L"駅|えき|通り|どおり|不動|池袋|いけぶくろ|台|だい", 1 | 2},
    {L"しゃけ", L"社家", L"鮭", L"鮭", L"がをのはもと", L"", L"", L"", 2},
    {L"つる", L"鶴|弦|釣る|吊る|ツル|鉉", L"蔓", L"つる", L"がをのにはも", L"伸び|のび|絡|からま|からみ|巻き|まきつ|誘引|ゆういん|支柱|しちゅう|剪定|せんてい",
     L"きゅうり|キュウリ|朝顔|あさがお|アサガオ|ゴーヤ|ごーや|かぼちゃ|カボチャ|さつまいも|サツマイモ|スイカ|すいかの|メロンの|めろんの|ぶどう|ブドウ|エンドウ|えんどう|つる性|グリーンカーテン|ぐりーんかーてん|眼鏡の|めがねの|メガネの", L"折り|おり|千羽|せんば|羽|飛|湖|釧路|くしろ", 2},
    {L"やかん", L"夜間|野間|薬缶", L"", L"やかん", L"でをのがには", L"沸|わか|わいた|お湯|おゆ|湯気|ゆげ|注|そそ", L"お湯を|おゆを|湯を|沸か|わかす|わかし|麦茶|むぎちゃ|コンロ|こんろ|ガス台", L"営業|えいぎょう|診療|しんりょう|照明|しょうめい|勤務|きんむ|工事|こうじ|外出|がいしゅつ", 2},
    {L"へた", L"下手", L"", L"へた", L"をがのもに", L"取|とって|とる|とり|切|きり|きって|落と|おと|下に|したに|部分|ぶぶん|くり抜|くりぬ|周り|まわり", L"トマト|とまと|なすの|ナスの|いちご|イチゴ|ピーマン|ぴーまん|柿の|かきの|実の|みの", L"すると|したら|すれば|上手|じょうず|絵|えが|歌|うたが|字|じが", 2},
    {L"きのみ", L"きのみ|木のみ|気のみ|着のみ", L"", L"木の実", L"をがのはもや", L"拾|ひろ|運|はこ|食べ|たべ|集め|あつめ|落ち|おち|ついば", L"鳥|とりが|とりの|リス|りすが|りすの|森|もりで|もりの|山で|やまで|秋|あきの", L"着の身|きのまま", 2},
    {L"はな", L"鼻", L"", L"花", L"がをにのからへ", L"", L"チョウが|ちょうが|チョウは|ちょうは|ハチが|はちが|ハチは|ミツバチ|みつばち|蜜を|みつを|昆虫|こんちゅう|花粉を|受粉|じゅふん", L"かんだ|かむ|水|みず|つま|詰ま|血|ちが|くしゃみ|花粉症|かふんしょう", 2},
    {L"とび", L"トビ|飛び|鳶", L"", L"跳び", L"がをのにはも", L"", L"縄跳び|なわとび|縄とび|二重|にじゅう|あや跳|あや|大縄|おおなわ", L"空|そら|鳥|とり", 0},
    {L"みつ", L"密|三|満|三つ", L"", L"蜜", L"がをのに", L"集め|あつめ|吸|すい|すう|ありか|場所|ばしょ|香り|かおり", L"ハチ|はちは|はちが|ミツバチ|みつばち|チョウ|ちょうが|花の|はなの|花から|はなから|昆虫|こんちゅう|りんごの|リンゴの", L"三密|さんみつ", 2},
};

// 128. Things in the house, the kitchen, the garden and outdoors that sound like another word
inline constexpr Homo kThing[] = {
    {L"くじ", L"九時|9時|９時", L"", L"くじ", L"でがを", L"当た|あた|外れ|はず|引い|引く|引き|引け|ひい|ひく|ひき|ひけ|選ば|えらば|選ん|えらん|決め|きめ|買|かった|かって",
     L"景品|けいひん|抽選|ちゅうせん|宝くじ|たからくじ|当せん|屋台の|やたいの|祭りの|まつりの|商店街の|しょうてんがいの", L"集合|しゅうごう|出発|しゅっぱつ|開店|かいてん|閉店|へいてん|開始|かいし|朝|あさ|夜|よる|午前|ごぜん|午後|ごご|電車|でんしゃ", 2},
    {L"ほこり", L"誇り|埃", L"", L"ほこり", L"がをのはもと",
     L"舞|まう|まっ|まい|かぶ|被っ|たま|溜|払|はら|吸|すい|すう|塊|かたまり|落と|おと|取る|取れ|取っ|とる|とれ|とって|ひど|だら|積も|つも|立た|たた|多い|おおい|付い|ついて|まみれ",
     L"掃除|そうじ|ベッドの下|べっどのした|工事|こうじ|棚|たなの|床|ゆかの|ゆかに|雑巾|ぞうきん|モップ|もっぷ|カーペット|かーぺっと|布団|ふとん|エアコン|えあこん|フィルター|ふぃるたー|解体|かいたい|換気|かんき|ごみ|ゴミ|押し入れ|おしいれ|倉庫|そうこ|くしゃみ",
     L"日本人|にほんじん|民族|みんぞく|仕事に|しごとに|持っ|もって|持つ|もつ|持ち|もち|胸|むね|思|おも|感じ|かんじ|家族|かぞく|故郷|こきょう|伝統|でんとう|職業|国民|取り戻|とりもど|傷|きず", 2},
    {L"ふん", L"分|糞|噴", L"", L"ふん", L"をがはの", L"持ち帰|もちかえ|拾|ひろ|始末|しまつ|片付|かたづ|被害|ひがい|踏|放置|ほうち|検査|けんさ",
     L"飼い主|かいぬし|犬の|いぬの|猫の|ねこの|鳩の|はとの|ハトの|カラスの|からすの|鳥の|とりの|シカの|鹿の|散歩|さんぽ|ペット|ぺっと|ネズミ|ねずみ|ウサギの|うさぎの", L"何分|なんぷん", 2},
    {L"ひび", L"日々|日び|日日", L"", L"ひび", L"がをも", L"入|はい|割れ|われ|見つ|みつ", L"", L"", 2},
    {L"ほうき", L"放棄|法規|蜂起|芳紀|箒", L"", L"ほうき", L"でをがの", L"掃|はいて|はいた|はく|はき|はか|払|はら|集め|あつめ|ちりとり", L"掃除|そうじ|ちりとり|落ち葉|おちば|玄関|げんかん|庭を|にわを|魔女|まじょ", L"権|けんり|相続|そうぞく|試合|しあい|責任|せきにん|所有|しょゆう", 2},
    {L"はさみ", L"挟み|鋏", L"", L"はさみ", L"でをがの", L"", L"", L"", 2},
    {L"のぼり", L"登り|上り|昇り|幟", L"", L"のぼり", L"をがは", L"しま|立て|たて|倒れ|たおれ|はため|出し|だして|出す|だす|片付|かたづ|飛ば|とば|並べ|ならべ",
     L"店先|みせさき|店の前|みせのまえ|旗|はたと|選挙|せんきょ|セール|せーる|商店街|しょうてんがい", L"坂|さか|山|やま|階段|かいだん|電車|でんしゃ|下り|くだり|新幹線|しんかんせん|エスカレーター|えすかれーたー|急|きゅう", 2},
    {L"わら", L"笑|藁|和良", L"", L"わら", L"をがでに", L"敷|しい|しく|しき|編|あん|あむ|束|たば|燃|もや|刈|集|あつ|かぶせ|かける",
     L"畑|はたけ|田んぼ|たんぼ|土の|つちの|納豆|なっとう|しめ縄|しめなわ|稲|いねの|マルチ|まるち|牛舎|ぎゅうしゃ|苗|なえの|株元|かぶもと", L"", 2},
    {L"あん", L"案|餡|暗", L"", L"あん", L"をがはも", L"",
     L"中華丼|ちゅうかどん|餃子|ぎょうざ|春巻|はるまき|肉まん|にくまん|たい焼き|たいやき|大福|だいふく|饅頭|まんじゅう|どら焼き|どらやき|最中|もなか|片栗粉|かたくりこ|とろみ|天津飯|てんしんはん|柏餅|かしわもち|団子|だんご|おはぎ|今川焼|いまがわやき|かに玉|かにたま|白玉|しらたま",
     L"会議|かいぎ|提案|ていあん|検討|けんとう|企画|きかく|予算|よさん|採用|さいよう|デザイン|でざいん|メニュー|めにゅー|商品|しょうひん|出し|だし|出た|でた", 2},
    {L"くし", L"駆使", L"", L"串", L"にをがのか", L"刺|さす|さし|打|うつ|うっ|焼|やい|やき|抜|ぬい|ぬく|外|はず", L"焼き鳥|やきとり|団子|だんご|肉を|にくを|バーベキュー|ばーべきゅー|おでん|魚を|さかなを", L"髪|かみを", 2},
    {L"くし", L"駆使", L"", L"くし", L"でをがの", L"", L"", L"", 2},
    {L"しょうじ", L"生じ|商事", L"", L"障子", L"にをがのはも", L"穴|あな|張|はり|はる|破|やぶ|開|あけ|あい|あく|閉|しめ|しま|貼|影|かげ|紙|がみ", L"畳|たたみ|ふすま|襖|和室|わしつ|猫|ねこ", L"会社|かいしゃ|株|かぶ", 2},
    {L"あざ", L"字|字名", L"", L"あざ", L"がをのに", L"でき|出来|なっ|なる|残|のこ|消|きえ|ある|あり|だら", L"ぶつけ|転ん|ころん|腕に|うでに|膝に|ひざに|足に|あしに|青い|あおい|体に|からだに", L"", 2},
    {L"もち", L"持ち", L"", L"餅", L"をがはも", L"膨|ふくら|焼|やい|やく|やけ|喉|のど|食べ|たべ|伸び|のび|切っ|きっ|きる|丸め|まるめ|配|くば", L"正月|しょうがつ|雑煮|ぞうに|きなこ|お汁粉|おしるこ|磯辺|いそべ|臼|うすと|杵|きねと|餅つき|もちつき",
     L"電池|でんち|バッテリー|ばってりー|充電|じゅうでん|化粧|けしょう|力|お金|おかね", 2},
    {L"くわ", L"桑", L"", L"くわ", L"でをの", L"耕|たがや|掘|ほっ|ほる|ほり", L"畑を|はたけを|土を|つちを|農具|のうぐ", L"葉|はを|実を|みを|木を|きを", 2},
    {L"つぼ", L"ツボ|坪", L"", L"つぼ", L"にをのが", L"生け|いけ|入れ|いれ|割|わっ|われ|漬|つけ|飾|かざ", L"花を|はなを|焼き物|やきもの|陶|とうげい|骨董|こっとう|梅干|うめぼし", L"押|おす|おし|マッサージ|まっさーじ|肩|かた|足|あし|笑|わら|鍼|はり|はま", 2},
    {L"なし", L"", L"梨", L"梨", L"をがはも", L"頂|いただ|もら|食べ|たべ|むい|むく|剥|皮|かわを|甘|あま|旬|しゅん|切っ|きって|届|とど|収穫|しゅうかく|送|おく|美味|おいし", L"", L"", 2 | 4},
    {L"しも", L"", L"霜", L"霜", L"がのはに", L"降|おり|溶|とけ|当た|あた|張|はって", L"", L"", 2 | 4},
    {L"きり", L"", L"霧", L"霧", L"がはにも", L"濃|こい|こく|出て|でて|でた|でる|晴れ|はれ|かかっ|かかる|立ち込|たちこ|深|ふか|発生|はっせい|包ま|つつま", L"視界|しかい|山頂|さんちょう|地面の近く|じめんのちかく|雲の|くもの|水滴|すいてき|もやと|濃霧", L"切り|きりが|キリ", 2 | 4},
};

// 4. Things people grow. Katakana when the sentence is about growing them.
inline constexpr sv kGrow =
    L"剪定|せんてい|株分け|かぶわけ|ランナー|らんなー|子株|こかぶ|袋掛け|袋かけ|ふくろかけ|ふくろがけ|受粉|授粉|じゅふん|つる返し|つるがえし|つる|がえし|ほだ木|ほだぎ|ほだ|原木|選果|せんか|土寄せ|つちよせ|"
    L"間引|まびき|種芋|たねいも|摘果|てきか|摘芯|摘心|てきしん|わき芽|わきめ|脇芽|誘引|追肥|ついひ|害虫|がいちゅう|カイガラムシ|かいがらむし|うどんこ病|うどんこびょう|炭疽|連作|れんさく|"
    L"栽培|さいばい|べと病|ベト病|べとびょう|病気になっ|びょうきになっ|品種改良|露地|ろじ|ハウスで|はうすで|食害|しょくがい|挿し木|さしき|接ぎ木|つぎき|出荷|しゅっか|苗木|なえぎ|収量|しゅうりょう|作付|さくつけ|播種|はしゅ|生育|せいいく|支柱|しちゅう|畝|うねに|うねを";
struct Crop { sv r, forms; };
inline constexpr Crop kCrops[] = {
    {L"たまねぎ", L"玉ねぎ|玉葱|玉ネギ"}, {L"きゅうり", L"胡瓜"}, {L"なす", L"茄子"}, {L"とまと", L""}, {L"かぼちゃ", L"南瓜"}, {L"さつまいも", L"さつま芋|薩摩芋|サツマ芋"},
    {L"じゃがいも", L"じゃが芋|ジャガ芋|馬鈴薯"}, {L"にんじん", L"人参"}, {L"さといも", L"里芋"}, {L"ごぼう", L"牛蒡|御坊|護謨"}, {L"ねぎ", L"葱"}, {L"にら", L"韮"}, {L"にんにく", L"大蒜"}, {L"しょうが", L"生姜|生薑"},
    {L"とうもろこし", L"玉蜀黍|唐黍"}, {L"えだまめ", L"枝豆"}, {L"そらまめ", L"空豆|蚕豆"}, {L"しいたけ", L"椎茸"}, {L"いちご", L"苺"}, {L"みかん", L"蜜柑"}, {L"りんご", L"林檎"}, {L"ぶどう", L"葡萄"},
    {L"すいか", L"西瓜"}, {L"もも", L""}, {L"びわ", L"枇杷"}, {L"さくらんぼ", L"桜桃|桜んぼ"}, {L"いちじく", L"無花果"}, {L"ゆず", L"柚子"}, {L"あじさい", L"紫陽花"}, {L"ひまわり", L"向日葵"},
};

// 16. Native nouns whose Katakana spelling is not the everyday one: a Katakana run of the text equal to the first
struct Native { sv kata, to; };
inline constexpr Native kNative[] = {
    {L"ネジ", L"ねじ"}, {L"タンス", L"たんす"}, {L"アゴ", L"あご"}, {L"ハッピ", L"はっぴ"}, {L"ヒゲ", L"ひげ"}, {L"シワ", L"しわ"}, {L"カギカッコ", L"かぎかっこ"}, {L"カギかっこ", L"かぎかっこ"},
    {L"カンナ", L"かんな"}, {L"ヤスリ", L"やすり"}, {L"ゴザ", L"ござ"}, {L"ゲップ", L"げっぷ"}, {L"モヤ", L"もや"}, {L"カンヌキ", L"かんぬき"}, {L"ヘラ", L"へら"}, {L"クズ", L"くず"},
    {L"タケノコ", L"たけのこ"}, {L"スキマ", L"隙間"}, {L"ノコギリ", L"のこぎり"}, {L"トゲ", L"とげ"}, {L"クリ", L"栗"}, {L"オトク", L"お得"}, {L"モノ", L"物"}, {L"サシスセソ", L"さしすせそ"},
};

inline bool tr_no(const Input& in, const Hit& h) { return h.re < in.r.size() && in.r[h.re] == L'の'; }
inline bool Near(const Input& in, sv list) {
    return Cue(in.left, list) || Cue(in.right, list) || Cue(in.leftR, list) || Cue(in.rightR, list);
}

inline bool Decide(const Input& in, std::wstring& out) {
    const std::wstring& r = in.r;
    const std::wstring& t = in.t;
    const int bits = in.bits;
    const bool alone = in.left.empty() && in.right.empty();
    Hit h;
    auto put = [&](sv s) { out = t.substr(0, h.a) + std::wstring(s) + t.substr(h.e); return out != t; };

    // ---- 2. animals that sound like another word (before 1: 鹿 at Nara, 鮭 on the plate)
    // 0 = none of them, 1 = replaced, 2 = one of them, right as it is
    auto homophone = [&](const Homo* first, const Homo* last) -> int {
        for (const Homo* q = first; q != last; ++q) {
            const Homo& x = *q;
            if (r.find(x.r) == std::wstring::npos) continue;
            std::wstring forms(x.own);
            if (!x.own.empty()) forms += L'|';
            forms += x.forms;
            if (!Find(in, x.r, forms, h)) continue;
            const sv tr = sv(r).substr(h.re);
            const Tail tail = TailOf(in, h);
            if (tail == kBad) continue;
            wchar_t pc = tr.empty() ? 0 : tr[0];
            if (tail == kEnd) { // cut off from its particle (しか|による, かも|に)
                const sv nr = sv(in.rightR).substr(0, in.rightR.find(L'|'));
                if (x.r == L"しゃけ" && (nr.empty() || nr == L"、" || nr == L"。") && Ends(in.left, L"と|や|、|は")) return put(L"鮭") ? 1 : 2;
                if (!Is(nr, L"が|を|に|の|は|も|と|や|で|には|にも|による|によって|とか|など")) continue;
                pc = nr[0];
            }
            if (x.tails.find(pc) == sv::npos) continue;
            // あり, かも, しか in Kana also are the ends of other phrases
            if ((x.flags & 2) && !LeftFree(in, h, !(h.form == 0 && Is(x.r, L"あり|かも|しか|しも|きり")))) continue;
            const sv now = sv(t).substr(h.a, h.e - h.a);
            const std::wstring to = x.to.empty() ? Kata(x.r) : std::wstring(x.to);
            const Next nx = After(in, h, 2);
            const sv restT = sv(t).substr(h.e), restR = sv(r).substr(h.re);
            const bool negHere = Cue(restT, x.neg) || Cue(restR, x.neg);
            const bool neg = negHere || Near(in, x.neg);
            bool yes = false;
            if (Is(now, x.own) && !(x.flags & 4) && x.to.empty()) {
                if (negHere) return 0; // 鯉のぼり
                yes = true;
            }
            if (!yes && !neg) {
                yes = Cue(nx.t, x.next) || Cue(nx.r, x.next) || Near(in, x.any) || Cue(restT, x.any) || Cue(restR, x.any);
                if (!yes && (x.flags & 8)) yes = Counted(in, nx);
                if (!yes && (x.flags & 1) && x.to.empty()) yes = Lives(in, h);
                if (!yes && x.next.empty() && x.any.empty()) yes = true;
            }
            if (!yes) continue;
            return now != to && put(to) ? 1 : 2;
        }
        return 0;
    };
    if ((bits & 2) && !alone) {
        const int k = homophone(std::begin(kHomo), std::end(kHomo));
        if (k != 0) return k == 1;
    }
    if ((bits & 2) && !alone) {
        if (Starts(r, L"ふなづり") && Starts(t, L"鮒釣り|フナ釣り") && !Near(in, L"池|いけで|川で|かわで|沼|ぬまで|へら|ヘラ")) { h = Hit{}; h.e = 3; return put(L"船釣り"); }
        // 三枚に|おろす
        if (Starts(r, L"おろ") && Starts(t, L"下ろ|降ろ|卸") && Ends(in.left, L"三枚に|二枚に|五枚に|大名|3枚に|2枚に")) { h = Hit{}; h.e = 1; return put(L"お"); }
        // a fence against animals
        if (Starts(r, L"さく") && Starts(t, L"作|策") && Is(sv(r).substr(2), L"|を|が|の|に|で") && (Ends(in.left, L"よけの|除けの|避けの") || Near(in, L"イノシシ|いのしし|シカが|しかが|シカに|しかに|牧場|ぼくじょう|家畜|かちく|羊が|ひつじが|獣|けもの|侵入防止")) &&
            (Near(in, L"立て|たて|越え|こえ|囲|かこ|設置|せっち|壊|こわ|直|なお|破|やぶ"))) { h = Hit{}; h.e = 1; return put(L"柵"); }
        if (Starts(r, L"ありがたかって") && Starts(t, L"あり") && Near(in, L"砂糖|さとう|お菓子|おかし|食べ|たべ|ごみ|ゴミ|くず|クズ|甘い|あまい|死骸|しがい|飴|あめに|アイス|あいす|庭|にわ")) { h = Hit{}; h.e = 2; return put(L"アリ"); }
        // 蚊|に|刺された
        if (r == L"か" && t != L"蚊" && !Ends(in.left, L"なに|だれ|どこ|いつ|どれ|何|誰")) {
            const sv rr = in.rightR; // readings are joined with a bar, so no list here
            const sv bite = rr.substr(0, 2) == L"に|" ? rr.substr(2) : rr.substr(0, 1) == L"に" ? rr.substr(1) : sv();
            if (Starts(bite, L"さされ|くわれ")) { out = L"蚊"; return true; }
        }
        // eggs and chicks: 孵る
        if (Starts(r, L"かえっ|かえり|かえる|かえら") && Starts(t, L"帰") && !Has(r, L"かえってき|かえってい|かえっていっ") && Ends(in.left, L"卵が|たまごが|卵、|卵は|卵も|ひなが|ヒナが|雛が|ひなは|ヒナは|卵が無事に|ひなが、無事に|ひなが無事に|ヒナが無事に")) { h = Hit{}; h.e = 1; return put(L"か" + r.substr(1, 1)); }
        // 金魚をすくう
        if (Starts(r, L"すくっ|すくう|すくい|すくえ|すくわ") && Starts(t, L"救") && Near(in, L"金魚|きんぎょ|メダカ|めだか|ヨーヨー|よーよー|スーパーボール|すーぱーぼーる|網で|あみで|おたま|スプーン|すぷーん|砂を|すなを|ドジョウ|アクを|あくを|泡を|あわを|両手で|りょうてで")) { h = Hit{}; h.e = 1; return put(L"すく"); }
        // ハチ公前
        if (r == L"はち" && t != L"ハチ" && (sv(in.rightR).substr(0, 5) == L"こう|まえ" || Starts(in.rightR, L"こうまえ"))) { out = L"ハチ"; return true; }
        if (r == L"こう" && t != L"公" && Ends(in.left, L"ハチ") && Starts(in.rightR, L"まえ")) { out = L"公"; return true; }
        // 夕まずめ: the hour for fishing
        if (Starts(r, L"ゆうまずめ|あさまずめ") && IsParticles(sv(r).substr(5))) { out = (r[0] == L'ゆ' ? L"夕" : L"朝") + r.substr(2); return out != t; }
        // [fish] が (N匹) つれた
        if (Starts(r, L"つれた|つれて|つれる|つれま|つれな|つれそう") && Starts(t, L"連れ") &&
            Has(in.left, L"アジが|アジは|サバが|イワシが|タイが|コイが|イカが|タコが|ブリが|アユが|マダイが|クロダイが|ヒラメが|カレイが|フグが|フナが|ナマズが|ヤマメが|イワナが|ニジマスが|メバルが|カサゴが|タチウオが|シーバスが|ブラックバスが|魚が|大物が|アジ、|魚は|匹")) { h = Hit{}; h.e = 1; return put(L"釣"); }
    }
    // ---- 1. names of wild animals and plants
    if (bits & 1) {
        for (const Wild& x : kWild) {
            if (r.find(x.r) == std::wstring::npos) continue;
            if (!Find(in, x.r, x.forms, h)) continue;
            const std::wstring to = x.to.empty() ? Kata(x.r) : std::wstring(x.to);
            if (x.own && h.form == 0) continue;
            const sv now = sv(t).substr(h.a, h.e - h.a);
            const sv restT = sv(t).substr(h.e);
            std::wstring follow(restT);
            follow += in.right;
            // set phrases: すずめの涙
            if (x.r == L"すずめ" && Starts(follow, L"の涙|のなみだ")) return now != L"すずめ" && put(L"すずめ");
            if (now == to) break;
            if (!x.not_.empty() && Starts(follow, x.not_)) break;
            const Tail tail = TailOf(in, h);
            if (tail == kBad) continue;
            if (alone && (tail == kEnd || tail == kCompound)) break; // a word typed on its own keeps the dictionary's spelling
            if (h.form != 2 && (x.r.size() <= 2 ? !LeftFree(in, h, true) || tail == kCompound : false)) break;
            return put(to);
        }
        // 蛍 is written in Kanji
        if (Find(in, L"ほたる", L"", h) && h.form != 1 && !alone) {
            const Tail tail = TailOf(in, h);
            if (tail != kBad && tail != kCompound) return put(L"蛍");
        }
    }
    // ---- 4. crops and garden flowers
    if ((bits & 4) && !alone) {
        for (const Crop& x : kCrops) {
            if (r.find(x.r) == std::wstring::npos) continue;
            if (!Find(in, x.r, x.forms, h)) continue;
            const std::wstring to = Kata(x.r);
            if (sv(t).substr(h.a, h.e - h.a) == to) break;
            const Tail tail = TailOf(in, h);
            if (tail == kBad || tail == kCompound) continue;
            if (h.form != 2 && x.r.size() <= 2 && !LeftFree(in, h, true)) break;
            const Next nx = After(in, h, 2);
            const std::wstring around = nx.t + L"|" + nx.r;
            bool yes = false;
            if (x.r == L"あじさい" || x.r == L"ひまわり") {
                const sv unit = tr_no(in, h) && h.re + 1 < r.size() ? sv(r).substr(h.re + 1) : sv(in.rightR);
                yes = Cue(around, L"剪定|せんてい|挿し木|さしき|植え替|うえかえ|種を|たねを|種が|たねが") || (tr_no(in, h) && Starts(unit, L"めが|めを|めは|めの|たねを|たねが|たねは|たねの")) ||
                      Ends(in.left, L"鉢植えの|鉢植え、") || EndsR(in.leftR, L"はちうえの");
            } else {
                yes = Near(in, kGrow) || Cue(around, kGrow);
                // Xの花が咲く, Xの木に虫がつく, crows and boars ate X
                if (!yes && tr_no(in, h)) yes = (Starts(nx.t, L"花が|花の|花は|花を") || Starts(nx.r, L"はなが|はなは|はなの")) || (Starts(nx.t, L"木に|木の|木を|木が") || Starts(nx.r, L"きに|きの|きを|きが"));
                if (!yes) yes = Near(in, L"カラスに|からすに|イノシシに|いのししに|サルに|さるに|ハクビシン|はくびしん|アブラムシ|あぶらむし") && Near(in, L"食べられ|たべられ|荒らされ|あらされ|つい|付い|やられ");
            }
            if (yes) return put(to);
            break;
        }
        if (Starts(r, L"じゅふん") && Starts(t, L"受粉") && Ends(in.left, L"人工")) { h = Hit{}; h.e = 2; return put(L"授粉"); }
        if (Starts(r, L"せんてい") && Starts(t, L"選定|先帝") && Near(in, L"ナス|なすの|トマト|とまとの|ブドウ|ぶどうの|ミカン|みかんの|リンゴ|りんごの|キュウリ|バラ|ばらの|梅の|うめの|桜の|さくらの|庭木|にわき|植木|うえき|果樹|かじゅ|盆栽|ぼんさい|枝|えだの|木の|きの|木を|きを|アジサイ|あじさいの|庭の|にわの|オリーブ|おりーぶの")) { h = Hit{}; h.e = 2; return put(L"剪定"); }
        if (r == L"つる" && t != L"つる" && Starts(in.rightR, L"がえし") && Near(in, L"さつまいも|サツマイモ|いもの|芋の|かぼちゃ|カボチャ|すいか|スイカ")) { out = L"つる"; return true; }
        if (Starts(r, L"てきか") && Starts(t, L"滴下") && Near(in, L"みかんの|ミカンの|りんごの|リンゴの|なしの|梨の|ももの|桃の|ぶどうの|ブドウの|かきの|柿の|果樹|かじゅ|メロンの|めろんの|スイカの|すいかの|実の|みの")) { h = Hit{}; h.e = 2; return put(L"摘果"); }
        if (Starts(t, L"トウ立") && Starts(r, L"とうだち")) { h = Hit{}; h.e = 2; return put(L"とう"); }
        if (Starts(t, L"アキナス") && Starts(r, L"あきなす")) { h = Hit{}; h.e = 4; return put(L"秋ナス"); }
        if (r == L"ほだ" && Starts(t, L"ホダ")) { out = L"ほだ"; return true; }
        if (Starts(r, L"ぎ") && Starts(t, L"技|木|着|疑") && EndsR(in.leftR, L"ほだ") && IsParticles(sv(r).substr(1))) { h = Hit{}; h.e = 1; return put(L"木"); }
        if (Find(in, L"あさがお", L"朝顔", h) && (Starts(sv(in.right), L"観察日記") || (Starts(sv(in.rightR), L"かんさつ|") && Has(in.rightR, L"にっき")) || Has(sv(t).substr(h.e), L"観察日記")) && h.form != 1 && TailOf(in, h) != kBad)
            return put(L"アサガオ");
    }
    // ---- 8. loanwords that sound like a native word
    if ((bits & 8) && !alone) {
        const sv nextR = sv(in.rightR).substr(0, in.rightR.find(L'|'));
        // テンポ: of music, speech, a story or work; 店舗 otherwise
        if (r.compare(0, 3, L"てんぽ") == 0 && t.compare(0, 2, L"店舗") == 0) {
            h = Hit{}; h.e = 2; h.re = 3;
            const sv tr = sv(r).substr(3);
            const Next nx = After(in, h, 2);
            const bool shop = Ends(in.left, L"この|その|あの|どの|他の|ほかの|近くの|前の|新しい|別の|駅の|当|各|全|実|社の|街の|町の|市内の|都内の") ||
                              Near(in, L"営業|えいぎょう|商品|しょうひん|在庫|ざいこ|開店|かいてん|閉店|へいてん|店長|てんちょう|受け取|うけと|来店|らいてん|お客|おきゃく|出店|しゅってん|立地|りっち|家賃|やちん");
            const bool topic = Ends(in.left, L"曲の|会話の|話の|音楽の|物語の|展開の|歌の|演奏の|仕事の|生活の|試合の|映画の|ドラマの|作品の|漫才の|ゲームの|セリフの|文章の|授業の|走る|歩く|話す|弾く|いい|よい|良い|速い|早い|遅い|ゆっくりした|軽快な|一定の|同じ|自分の|アップ|スロー|速めの|遅めの") ||
                               EndsR(in.leftR, L"きょくの|かいわの|はなしの|おんがくの|ものがたりの|てんかいの|うたの|えんそうの|せいかつの|しあいの");
            const bool about = Near(in, L"曲を|きょくを|曲が|曲に|リズム|りずむ|メトロノーム|めとろのーむ|演奏|えんそう|ピアノ|ぴあの|ギター|ぎたー|ドラム|どらむ|ダンス|だんす|歌を|うたを|歌い|会話|かいわ|ストーリー|すとーりー|シーズン|しーずん|展開|てんかい|物語|ものがたり|ラップ|音楽|おんがく|映画|えいが|小説|しょうせつ|漫才|まんざい|コント|走る|はしる");
            const bool verb = (tr.empty() && Starts(nextR, L"よく|よい|よかっ|あっぷ")) || Starts(tr, L"よく|よい|よかっ|あっぷ") ||
                              (Starts(tr, L"を") && Cue(nx.r, L"あげ|おと|はや|おそ|あわ|かえ|つか|きーぷ|たも|くず|みだ|とりもど")) ||
                              (Starts(tr, L"が") && Cue(nx.r, L"はや|おそ|よく|よく|よい|よかっ|いい|よすぎ|わる|おち|あがら|あわ|あう|みだ|ずれ|ゆっくり|くず|ちがう")) ||
                              (Starts(tr, L"で") && Cue(nx.r, L"すす|ある|はな|はし|ひい|ひく|うた|えんそう|よめ|てんかい|たいくつ|たんたん"));
            // a shop is never 乱れる, ずれる, 速い, and "テンポの|いい" is about pace
            const sv nr = nextR;
            const bool strong = (Is(tr, L"が|も|は") && Starts(nr, L"みだ|ずれ|はや|おそ|あわ|あう|あっ|くず|おち|あがっ|あがら|ゆっくり")) ||
                                (tr == L"の" && Starts(nr, L"いい|よい|よさ|よく|はや|おそ|みだ|ずれ"));
            if (!shop && (topic || strong || (verb && (about || tr.empty() || Starts(tr, L"よ|あっぷ|を"))))) return put(L"テンポ");
        }
        // キット + a case particle (the adverb きっと takes none); 組み立て|きっと, 手作りきっと
        {
            const size_t p = r.find(L"きっと");
            const size_t a = t.find(L"きっと");
            if (p != std::wstring::npos && a != std::wstring::npos) {
                const sv tr = sv(r).substr(p + 3), tt = sv(t).substr(a + 3);
                const bool compound = p > 0 && a > 0 && (IsJ(t[a - 1]) || IsK(t[a - 1]) || Ends(sv(t).substr(0, a), L"手作り|組み立て"));
                const bool caseP = tt == tr && Is(tr, L"が|を|の|には|にも|では|でも|も|に|で|は|と|や|から|だけ|なら|付き");
                const bool sure = Is(tr, L"が|を|の|や|から");
                if (((p == 0 && a == 0) || compound) && ((caseP && (sure || compound)) ||
                    (caseP && Near(in, L"組み立て|くみたて|作る|つくる|作れ|つくれ|作っ|つくっ|買っ|かった|かって|手作り|てづくり|使え|つかえ|使っ|つかっ|同梱|セット|せっと|プラモ|ぷらも|模型|もけい|工作|こうさく|検査|けんさ|レゴ|ガンプラ|材料|ざいりょう|初心者|しょしんしゃ|説明書|せつめいしょ")))) {
                    h = Hit{}; h.a = a; h.e = a + 3;
                    return put(L"キット");
                }
            }
        }
        // フリマで売る
        if (r.compare(0, 3, L"ふりま") == 0 && Is(sv(r).substr(3), L"で|に|の|を|が|は|も|へ|と|や|でも|では|にも|とか|などで|から") && t.compare(0, 3, L"フリマ") != 0) {
            const bool sure = Is(sv(r).substr(3), L"の|を|が|や|へ|から");
            if (sure || Near(in, L"売|うって|うった|うる|うれ|買|かった|かって|かう|出品|しゅっぴん|出店|しゅってん|出し|だした|だして|出す|だす|アプリ|あぷり|メルカリ|めるかり|中古|ちゅうこ|不用品|ふようひん|不要品|値下げ|ねさげ|値切|ねぎ|掘り出|ほりだし|見つけ|みつけ|手作り|てづくり|送料|そうりょう|古着|ふるぎ|会場|かいじょう|開催|かいさい|並べ|ならべ|安く|やすく")) {
                out = L"フリマ" + r.substr(3);
                return out != t;
            }
        }
        // 二十五|パーセント: the word, not the sign, after a number in Kanji
        if (r.compare(0, 5, L"ぱーせんと") == 0 && !t.empty() && (t[0] == L'%' || t[0] == 0xFF05) && !in.left.empty() && sv(L"〇一二三四五六七八九十百千数何").find(in.left.back()) != sv::npos) {
            h = Hit{}; h.e = 1;
            return put(L"パーセント");
        }
        // ライン: of a car park, a court, a factory
        if (r.compare(0, 3, L"らいん") == 0 && t.compare(0, 4, L"LINE") == 0 &&
            (Ends(in.left, L"駐車場の|コートの|道路の|車道の|白い|黄色い|赤い|太い|細い|工場の|製造|生産|組立|組み立て|ゴール|スタート|合格|センター|サイド|ボーダー|体の|ボディー|フェイス|床の|地面の|グラウンドの|校庭の|目標の|最低|境界の|横断歩道の|まぶたの|眉の|目の|首の|下の|上の") ||
             Near(in, L"はみ出|はみだ|踏ん|踏み|ふんで|引いて|ひいて|引く|ひく|沿って|そって|越え|こえ|白線|はくせん|消えかけ|きえかけ"))) {
            h = Hit{}; h.e = 4;
            return put(L"ライン");
        }
        // a switch is オン
        if (Is(r, L"おんに|おんの|おんで") && Has(in.right, L"なっ|なり|なる|し|切り替|まま") && !t.empty() && t.compare(0, 2, L"オン") != 0 &&
            Near(in, L"カメラ|かめら|マイク|まいく|電源|でんげん|スイッチ|すいっち|設定|せってい|通知|つうち|機能|きのう|モード|もーど|Wi-Fi|WiFi|わいふぁい|ぶるーとぅーす|アラーム|あらーむ|エアコン|えあこん|ライト|らいと|ボタン|ぼたん|位置情報|いちじょうほう|タイマー|たいまー|GPS|ミュート|みゅーと|字幕|じまく")) {
            out = L"オン" + r.substr(2);
            return true;
        }
        if (r.compare(0, 2, L"らん") == 0 && t.compare(0, 1, L"欄") == 0 && Ends(in.left, L"朝|夜|よる|昼|夕方|週末|早朝|今朝の|皇居") && Near(in, L"キロ|きろ|走|はし|分|周|始め|はじめ|習慣|しゅうかん|日課|にっか|ジョギング")) { h = Hit{}; h.e = 1; return put(L"ラン"); }
        if (r.compare(0, 2, L"とれ") == 0 && t.compare(0, 2, L"取れ") == 0 && Ends(in.left, L"脳|筋|体幹") && IsParticles(sv(r).substr(2))) { h = Hit{}; h.e = 2; return put(L"トレ"); }
        if (r == L"まま" && t == L"まま" && in.left.empty() && Starts(in.right, L"、|！|？|。")) { out = L"ママ"; return true; }
        if (Has(r, L"ぜんかくかな|はんかくかな") && t.find(L"角仮名") != std::wstring::npos) { h = Hit{}; h.a = t.find(L"角仮名") + 1; h.e = h.a + 2; return put(L"カナ"); }
        if (r.compare(0, 2, L"かな") == 0 && t.compare(0, 2, L"仮名") == 0 && Ends(in.left, L"全角|半角")) { h = Hit{}; h.e = 2; return put(L"カナ"); }
        // verbs made of a loanword
        if (Starts(r, L"だぶっ|だぶる|だぶり|だぶら") && Starts(t, L"だぶっ|だぶる|だぶり|だぶら")) { h = Hit{}; h.e = 2; return put(L"ダブ"); }
        if (Starts(r, L"うける|うけた|うけて") && Starts(t, L"受ける|受けた|受けて|うける|うけた|うけて") && Ends(in.left, L"マジで|まじで|めっちゃ|めちゃくちゃ|ちょー|超|ほんと")) { h = Hit{}; h.e = 2; return put(L"ウケ"); }
        if (r.compare(0, 3, L"とんし") == 0 && Starts(t, L"t車|ｔ車")) { h = Hit{}; h.e = 1; return put(L"トン"); }
        // 朝市
        if (r.compare(0, 4, L"あさいち") == 0 && Starts(t, L"朝イチ|朝一") && ((Ends(in.left, L"曜日の|曜の|港の|漁港の|駅前の|名物の") && !Starts(sv(r).substr(4), L"で|に|の|から")) || Near(in, L"野菜|やさい|新鮮|しんせん|屋台|やたい|海産|かいさん|函館|輪島|高山|朝どれ|開かれ|ひらかれ"))) { h = Hit{}; h.e = 3 <= t.size() && t[1] == L'イ' ? 3 : 2; return put(L"朝市"); }
        // offal
        if (Starts(r, L"はらみ|たんと|たんを|たんが|たんや") && Is(sv(r).substr(r[0] == L'は' ? 3 : 2), L"|が|を|と|の|も|は|や") && !Starts(t, L"ハラミ|タン") &&
            (Near(in, L"はらみ|ハラミ|タンと|たんと|タンを|カルビ|かるび|ホルモン|ほるもん|焼き肉|やきにく|焼肉|ロース|ろーす|牛|塩|しお|レモン|れもん|ミノ|みのと"))) {
            out = (r[0] == L'は' ? L"ハラミ" + r.substr(3) : L"タン" + r.substr(2));
            return out != t;
        }
    }
    // ---- 64. Katakana made of a particle or of another word
    if ((bits & 64) && !alone) {
        const sv nextR = sv(in.rightR).substr(0, in.rightR.find(L'|'));
        const wchar_t lb = in.left.empty() ? 0 : in.left.back();
        // 長|時間, 長|電話, 長|袖
        if (r == L"なが" && t != L"長" && Starts(nextR, L"じかん|でんわ|そで|ぐつ|ねぎ|いす|ばなし|びき|もち|つづき|いき")) { out = L"長"; return true; }
        // 寝る|一時間前
        if (Starts(r, L"ねる") && Starts(t, L"ネル") && !Near(in, L"シャツ|しゃつ|生地|きじ|ドリップ|どりっぷ|コーヒー|こーひー|フィルター|フランネル|パジャマ|布")) { h = Hit{}; h.e = 2; return put(L"寝る"); }
        // [noun]|と + noun, read as one Katakana word
        if (lb && (IsK(lb) || IsJ(lb))) {
            struct PtoN { sv r, bad, to, cue; };
            static constexpr PtoN kP[] = {
                {L"とらべる", L"トラベル", L"とラベル", L""},
                {L"とらっぷ", L"トラップ", L"とラップ", L"キッチン|きっちん|ホイル|ほいる|アルミ|あるみ|皿|さら|タッパー|たっぱー|袋|ふくろ|ペーパー|ぺーぱー|輪ゴム|わごむ|洗剤|せんざい|スポンジ|すぽんじ|買|かう|かって|かった"},
                {L"とりっぷ", L"トリップ", L"とリップ", L"ファンデ|ふぁんで|アイシャドウ|マスカラ|ますから|チーク|ちーく|化粧|けしょう|コスメ|こすめ|メイク|めいく"},
                {L"とれんち", L"トレンチ", L"とレンチ", L"スパナ|すぱな|ドライバー|どらいばー|ペンチ|ぺんち|工具|こうぐ"},
                {L"とらんぷ", L"トランプ", L"とランプ", L"テント|てんと|寝袋|ねぶくろ|電池|でんち"},
                {L"とす", L"トス", L"と酢", L"重曹|じゅうそう|塩|しお|砂糖|さとう|醤油|しょうゆ|みりん|油|あぶら|だし|水|みず|ごま|クエン酸"},
            };
            for (const PtoN& x : kP) {
                if (!Starts(r, x.r) || !Starts(t, x.bad) || !IsParticles(sv(r).substr(x.r.size()))) continue;
                if (!x.cue.empty() && !Near(in, x.cue)) continue;
                h = Hit{}; h.e = x.bad.size();
                return put(x.to);
            }
        }
        // 祖父と|長い時間: somebody one talks, plays or walks with
        if (r == L"そふと" && t == L"ソフト" && (Starts(in.rightR, L"いっしょ|しょうぎ|ごを|さんぽ|はなし|はなす|でんわ|りょこう|でかけ|つりに|ながい|すごし|すごす|くらし|くらす|そぼ|あそ|むかし|こども|ちちが|ははが") &&
            !Near(in, L"インストール|いんすとーる|更新|こうしん|パソコン|ぱそこん|無料|むりょう|データ|でーた|ゲーム|げーむ|編集|へんしゅう|使っ|つかっ|使う|つかう"))) { out = L"祖父と"; return true; }
        // 蝶結び, 蝶番
        if (Starts(t, L"チョウ結び|チョウ番|ちょう結び|ちょう番")) { h = Hit{}; h.e = 3; return put(L"蝶"); }
        // 丸半|日, 大受け, 江の島, たこ糸, 安全帯, 通知音 (通知オンにする stays)
        if (r == L"まるはん" && t == L"マルハン" && Starts(nextR, L"にち")) { out = L"丸半"; return true; }
        if (Starts(t, L"安全タイ") && Starts(r, L"あんぜんたい") && IsParticles(sv(r).substr(6))) { h = Hit{}; h.a = 2; h.e = 4; return put(L"帯"); }
        if (Starts(t, L"通知オン") && Starts(r, L"つうちおん") && Is(sv(r).substr(5), L"|を|が|の|は|も|で|だけ")) { h = Hit{}; h.a = 2; h.e = 4; return put(L"音"); }
        if (Starts(t, L"大ウケ") && Starts(r, L"おおうけ")) { h = Hit{}; h.a = 1; h.e = 3; return put(L"受け"); }
        if (Starts(t, L"江ノ島") && !Starts(sv(t).substr(3), L"駅|電|線") && !Starts(in.right, L"駅|電")) { h = Hit{}; h.a = 1; h.e = 2; return put(L"の"); }
        if (Starts(t, L"タコ糸|タコ揚げ|タコあげ")) { h = Hit{}; h.e = 2; return put(L"たこ"); }
        // やらせ|たら: the verb
        if (r == L"やらせ" && t == L"ヤラセ" && Starts(nextR, L"た|て|る|ら|な|よう|ま")) { out = L"やらせ"; return true; }
        // 元彼
        if (Starts(r, L"もとかれ") && Starts(t, L"元カレ")) { h = Hit{}; h.e = 3; return put(L"元彼"); }
        // 暮らす人
        if (r == L"くらす" && t == L"クラス" && Starts(nextR, L"ひと|ひとの|ひとが|ひとび|ことに|ことが|ための|ために|なら|のは|のが|には|うち") && Ends(in.left, L"で|に|と|、")) { out = L"暮らす"; return true; }
        // 物 and サービス
        if (Starts(t, L"ハズレ") && Starts(r, L"はずれ") && Ends(in.left, L"予報|予想|予報が|予想が")) { h = Hit{}; h.e = 3; return put(L"外れ"); }
        if (Is(r, L"じんと|じーんと") && Starts(t, L"ジン|ジーン") && Starts(nextR, L"くる|きた|きて|き|する|した|して|しみ")) { out = r; return true; }
    }
    // ---- 16. household goods, body, native nouns
    if ((bits & 16) && !alone) {
        // rare Kanji of the same things (a run of its own)
        {
            struct Rare { sv r, bad, to; };
            static constexpr Rare kRare[] = {{L"あご", L"顎", L"あご"}, {L"はっぴ", L"法被", L"はっぴ"}, {L"たんす", L"箪笥", L"たんす"}, {L"ねじ", L"螺子|捻子|捩子", L"ねじ"}, {L"ひげ", L"髭|鬚|髯", L"ひげ"}, {L"とげ", L"棘|刺", L"とげ"},
                {L"よもぎ", L"蓬", L"よもぎ"}, {L"しそ", L"紫蘇", L"しそ"}, {L"たれ", L"誰", L"たれ"}, {L"たけのこ", L"筍|竹の子", L"たけのこ"}};
            for (const Rare& x : kRare) {
                if (r.compare(0, x.r.size(), x.r) != 0 || !Find(in, x.r, x.bad, h, false) || h.form != 2) continue;
                return put(x.to);
            }
        }
        // はっぴを|着る
        if (Starts(r, L"きる|きて|きた|きてい|きます") && Starts(t, L"切|斬") && Ends(in.left, L"はっぴを|法被を|ハッピを")) { h = Hit{}; h.e = 1; return put(L"着"); }
        // とげ|が (遂げ)
        if (r == L"とげ" && t == L"遂げ" && Is(sv(in.rightR).substr(0, in.rightR.find(L'|')), L"が|を|の|に|は|も")) { out = r; return true; }
        // 栗 as food
        if (r.compare(0, 2, L"くり") == 0 && t.compare(0, 2, L"くり") == 0) {
            const sv tr = sv(r).substr(2);
            const std::wstring after = std::wstring(tr) + in.rightR;
            if (Starts(tr, L"ごはん|ひろい|きんとん|ようかん|もなか") || (Starts(tr, L"の|を|が|と|や|は|も") && Cue(after, L"かわを|かわが|しぶかわ|けーき|かんろに|もんぶらん|むい|むく|むき|ゆで|ひろ|たべ|みが|いが|きに|きの|おいし|あま|やき|やい"))) { h = Hit{}; h.e = 2; return put(L"栗"); }
        }
        for (size_t s = 0; s < t.size();) {
            if (!IsK(t[s])) { ++s; continue; }
            size_t e = s;
            while (e < t.size() && IsK(t[e])) ++e;
            const sv run = sv(t).substr(s, e - s);
            for (const Native& x : kNative) {
                if (run != x.kata) continue;
                std::wstring hr(run);
                for (auto& c : hr) if (c >= 0x30A1 && c <= 0x30F6) c = (wchar_t)(c - 0x60);
                if (r.find(hr) == std::wstring::npos) break;
                const wchar_t pv = s > 0 ? t[s - 1] : (in.left.empty() ? 0 : in.left.back());
                if (IsK(pv)) break;
                if (run == L"モノ" && (s > 0 || IsJ(pv) || !Starts(sv(t).substr(e), L"や|の|を|が|に"))) break;
                if (run == L"カンナ" && Near(in, L"花|はなが|はなの|咲|さい|赤い|あかい|庭|にわ|植え|うえ|さん|ちゃん")) break; // the flower, a name
                if (run == L"クズ" && !(Ends(sv(t).substr(0, s), L"の") || Ends(in.left, L"の"))) break;         // お菓子の|くず; クズ as a scolding word stays
                if (run == L"クズ" && Ends(in.left, L"人間の|男の|女の")) break;
                h = Hit{}; h.a = s; h.e = e;
                return put(x.to);
            }
            s = e;
        }
    }
    // ---- 32. mimetic words
    if ((bits & 32) && !alone) {
        // busy: バタバタする
        size_t p = t.find(L"ばたばた");
        if (p != std::wstring::npos && r.find(L"ばたばた") != std::wstring::npos) {
            const sv rest = sv(t).substr(p + 4);
            const bool noun = p == 0 || !IsH(t[p - 1]) || sv(L"にとでがはも").find(t[p - 1]) != sv::npos;
            const bool busy = (rest.empty() && (Starts(in.right, L"し|す|。|！|だ|で") || Starts(in.rightR, L"し|す|。|！|だ|で"))) || (rest.empty() && in.right.empty()) || Starts(rest, L"し|す|だ|で|の|と忙|も");
            const bool body = Near(in, L"廊下|ろうか|足を|あしを|足音|あしおと|羽を|はねを|羽|風|かぜで|かぜに|カーテン|かーてん|走|はし|扉|とびら|ドア|どあ|窓|まど|暴れ|あばれ|扇|うちわ|倒れ|たおれ|布団|ふとん");
            if (noun && busy && !body) { h = Hit{}; h.a = p; h.e = p + 4; return put(L"バタバタ"); }
        }
        // a sound with ー: ピーピー, ザーザー, ゼーゼー
        for (size_t q = 0; q + 4 <= t.size(); ++q) {
            if (t[q + 1] != L'ー' || t[q + 3] != L'ー' || t[q] != t[q + 2] || sv(L"ぴびぶぷぜざごがぐひぽぼめも").find(t[q]) == sv::npos) continue;
            if (q > 0 && IsH(t[q - 1]) && sv(L"がはにでをもと").find(t[q - 1]) == sv::npos) continue;
            h = Hit{}; h.a = q; h.e = q + 4;
            return put(Kata(sv(t).substr(q, 4)));
        }
        // one Katakana letter + ー + っと: パーっと -> ぱーっと
        if (t.size() >= 4 && IsK(t[0]) && t[0] != L'ー' && t[1] == L'ー' && sv(t).substr(2, 2) == L"っと" && r.size() >= 4 && r[1] == L'ー') {
            h = Hit{}; h.e = 2;
            return put(sv(r).substr(0, 2));
        }
        struct Mim { sv from, to; };
        static constexpr Mim kMim[] = {{L"ツルッと", L"つるっと"}, {L"テキパキ", L"てきぱき"}, {L"ギリギリ", L"ぎりぎり"}, {L"スルッと", L"するっと"}, {L"ポロッと", L"ぽろっと"}, {L"チラッと", L"ちらっと"},
            {L"ホッと", L"ほっと"}, {L"サッと", L"さっと"}, {L"パッと", L"ぱっと"}, {L"グッと", L"ぐっと"}, {L"ジッと", L"じっと"}, {L"ボーッと", L"ぼーっと"}, {L"スーッと", L"すーっと"}};
        for (const Mim& x : kMim) {
            const size_t q = t.find(x.from);
            if (q == std::wstring::npos || r.find(x.to) == std::wstring::npos || (q > 0 && IsK(t[q - 1]))) continue;
            if (q + x.from.size() < t.size() && IsK(t[q + x.from.size()])) continue; // part of a name: ギリギリダンス
            h = Hit{}; h.a = q; h.e = q + x.from.size();
            return put(x.to);
        }
        // ばたばた|しそう, ピーピー|なっている: the words after a mimetic one
        {
            const sv l = in.left;
            const bool twice = l.size() >= 4 && l[l.size() - 1] == l[l.size() - 3] && l[l.size() - 2] == l[l.size() - 4] && (IsK(l.back()) || IsH(l.back()));
            if (twice && r == L"しそう" && t == L"思想") { out = r; return true; }
            if (twice && l.back() == L'ー' && Starts(r, L"なっ|なる|なり") && !Starts(t, L"鳴") && (t[0] == L'な' || t[0] == L'成')) { h = Hit{}; h.e = 1; return put(L"鳴"); }
            if (r == L"のびた" && t == L"のび太" && !l.empty() && sv(L"がもは").find(l.back()) != sv::npos) { out = L"伸びた"; return true; }
        }
        // ヤバかった -> やばかった
        if (Starts(t, L"ヤバい|ヤバか|ヤバく|ヤバす|ヤバそ") && r.compare(0, 2, L"やば") == 0) { h = Hit{}; h.e = 2; return put(L"やば"); }
        // ぐっと|くる, ピンと|くる: the verb in Hiragana
        if (Starts(r, L"くる|きた|きて|きます|こない|こなかった") && Starts(t, L"来") && EndsR(in.leftR, L"じんと|じーんと|ぐっと|ぴんと|かちんと|がつんと|びびっと|きゅんと|ずしんと|がーんと|ぐさっと|どきっと")) { out = r; return true; }
        // adverbs of state: うやむや, 途切れ途切れ
        if (Starts(t, L"有耶無耶") && Starts(r, L"うやむや")) { h = Hit{}; h.e = 4; return put(L"うやむや"); }
        if (Starts(t, L"とぎれとぎれ") && Starts(r, L"とぎれとぎれ")) { h = Hit{}; h.e = 6; return put(L"途切れ途切れ"); }
    }
    // ---- 128. things in the house, the kitchen, the garden and outdoors
    if ((bits & 128) && !alone) {
        if (r == L"ほうきでは" && Starts(in.rightR, L"いて|いた|いと")) { out = L"ほうきで掃"; return true; } // cut in the middle: ほうきでは|いて
        const int k = homophone(std::begin(kThing), std::end(kThing));
        if (k != 0) return k == 1;
        if (Starts(r, L"ほこりっぽ|ほこりだらけ|ほこりまみれ") && Starts(t, L"誇り|埃")) { h = Hit{}; h.e = t[0] == L'埃' ? 1 : 2; return put(L"ほこり"); }
        if (Starts(r, L"はい|はく|はき") && Starts(t, L"は|吐|履|穿") && !Starts(r, L"はいり|はいっ|はいる") && EndsR(in.leftR, L"ほうきで|もっぷで")) { h = Hit{}; h.e = 1; return put(L"掃"); }
        if (Starts(r, L"きる|きり|きれ") && Starts(t, L"き|着") && EndsR(in.leftR, L"はさみで|ほうちょうで|かったーで|のこぎりで")) { h = Hit{}; h.e = 1; return put(L"切"); }
        // Kanji nobody writes for them
        struct Plain { sv r, bad, to; };
        static constexpr Plain kPlain[] = {{L"やけど", L"火傷", L"やけど"}, {L"つらら", L"氷柱", L"つらら"}, {L"ふもと", L"麓", L"ふもと"}, {L"ほとり", L"辺|畔", L"ほとり"}, {L"あく", L"灰汁", L"あく"}, {L"はらわた", L"腸", L"はらわた"},
            {L"はけ", L"刷毛", L"はけ"}, {L"かぶと", L"甲|冑", L"かぶと"}, {L"わきめ", L"脇芽", L"わき芽"}, {L"しょうぶゆ", L"菖蒲湯", L"しょうぶ湯"}, {L"うちがま", L"うちがま", L"内釜"}};
        for (const Plain& x : kPlain) {
            if (r.find(x.r) == std::wstring::npos || !Find(in, x.r, x.bad, h) || h.form != 2) continue;
            return put(x.to);
        }
        // cut in the middle: うち|がまを
        if (r == L"うち" && t != L"内" && Starts(in.rightR, L"がま")) { out = L"内"; return true; }
        if (Starts(r, L"がま") && Ends(in.left, L"内") && EndsR(in.leftR, L"うち") && IsParticles(sv(r).substr(2))) { out = L"釜" + r.substr(2); return true; }
        // 霧が濃く|て前が見えない (手前), ほこりが|舞う (待つ), わらを|敷く, 畑に霜が|降りる
        if (Starts(r, L"てまえ") && Starts(t, L"手前") && Starts(in.rightR, L"みえ|みづら|みにく|まった") && Ends(in.left, L"濃く|暗く|くらく|まぶしく|眩しく|激しく|はげしく|強く|高く|大きく|多く")) { h = Hit{}; h.e = 2; return put(L"て前"); }
        if (Starts(r, L"まう|まっ|まい") && Starts(t, L"待|巻|真|参") && Ends(in.left, L"ほこりが|花びらが|はなびらが|雪が|粉が|花粉が|落ち葉が|木の葉が|チョウが|蝶が")) { h = Hit{}; h.e = 1; return put(L"舞"); }
        if (Starts(r, L"しく|しい|しき|しか") && Starts(t, L"し") && Ends(in.left, L"わらを|藁を|鉢底石を|マルチを|ござを|敷きわらを|防草シートを")) { h = Hit{}; h.e = 1; return put(L"敷"); }
        if (const size_t p = t.find(L"にしもが"); p != std::wstring::npos && p > 0 && r.find(L"にしもが") != std::wstring::npos && Starts(in.rightR, L"おり|つい|ふっ|はっ")) { h = Hit{}; h.a = p + 1; h.e = p + 3; return put(L"霜"); }
        if (Starts(r, L"さす|さし|ささ|させ") && Starts(t, L"指|差|挿|射") && EndsR(in.leftR, L"くしに")) { h = Hit{}; h.e = 1; return put(L"刺"); }
        if (Starts(r, L"あおぐ|あおい|あおぎ|あおが") && Starts(t, L"仰|青") && EndsR(in.leftR, L"うちわで|せんすで|おうぎで")) { h = Hit{}; h.e = 1; return put(L"あお"); }
        // 桜|満開, 桜祭り
        if (Starts(r, L"さくら") && Starts(t, L"さくら|サクラ")) {
            const sv tr = sv(r).substr(3), nr = sv(in.rightR);
            if ((tr.empty() && Starts(nr, L"まんかい|ぜんせん|なみき|まつり|ふぶき")) || Starts(tr, L"まんかい|ぜんせん|なみき|ふぶき|のき|のはな|がさ|がち|がまんかい|がかいか") ) { h = Hit{}; h.e = 3; return put(L"桜"); }
            if (Starts(tr, L"まつり") && t.size() >= 6 && t.compare(3, 3, L"まつり") == 0) { h = Hit{}; h.e = 6; return put(L"桜祭り"); }
        }
        // スイカの|玉, 柿|もぎ
        if (Starts(r, L"たま") && Starts(t, L"たま|球|弾") && IsParticles(sv(r).substr(2)) && Ends(in.left, L"スイカの|すいかの|キャベツの|きゃべつの|レタスの|れたすの|白菜の|メロンの|めろんの|玉ねぎの|タマネギの")) { h = Hit{}; h.e = t[0] == L'た' ? 2 : 1; return put(L"玉"); }
        if (Starts(r, L"もぎ") && Starts(t, L"模擬|茂木") && IsParticles(sv(r).substr(2)) && Ends(in.left, L"柿|かき|カキ|梨|なし|りんご|リンゴ|ぶどう|ブドウ|みかん|ミカン|さくらんぼ|サクランボ|桃|もも|トマト|びわ|とうもろこし|トウモロコシ|果物|梅")) { h = Hit{}; h.e = 2; return put(L"もぎ"); }
        // 水を|あげる
        if (Starts(r, L"あげ") && Starts(t, L"揚げ|上げ") && (Ends(in.left, L"水|水を|水も|お水|お水を|肥料を|えさを|餌を|エサを|おやつを|ミルクを|ごはんを|ご飯を") || (Ends(in.left, L"たっぷり|少し|毎日|毎朝|こまめに|少しずつ") && Near(in, L"水やり|みずやり|水を|みずを")))) { h = Hit{}; h.e = 1; return put(L"あ"); }
        // 各戸に|配る, 駅|ナカの, 漫画の|コマ割り, 見ざる言わざる聞かざる
        if (Starts(r, L"かっこに|かっこへ") && Starts(t, L"カッコ|格好|括弧|かっこ") && Starts(in.rightR, L"くば|はいふ|はいたつ|ほうもん|とどけ")) { out = L"各戸" + r.substr(3); return true; }
        if (Starts(r, L"なか") && Starts(t, L"中野|中の") && Ends(in.left, L"駅") && Starts(r, L"なかの")) { h = Hit{}; h.e = 2; return put(L"ナカの"); }
        if (Starts(r, L"えきなか") && Starts(t, L"エキナカ|駅なか|駅中|駅仲") && IsParticles(sv(r).substr(4))) { out = L"駅ナカ" + r.substr(4); return true; }
        if (Starts(r, L"こまわり") && Starts(t, L"小回り") && Near(in, L"漫画|マンガ|まんが|コミック|こみっく|ページ|ぺーじ|絵コンテ|えこんて|吹き出し|ふきだし|作画|さくが")) { h = Hit{}; h.e = 3; return put(L"コマ割り"); }
        if (r == L"みざる" && Has(in.rightR, L"いわざる|きかざる")) { out = L"見ざる"; return out != t; }
        if (Starts(r, L"きかざる") && Has(in.leftR, L"いわざる|みざる")) { out = L"聞かざる" + r.substr(4); return out != t; }
    }
    return false;
}

} // namespace ksense
