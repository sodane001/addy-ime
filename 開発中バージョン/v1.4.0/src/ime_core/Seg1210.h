#pragma once
// Addy IME v1.2.10 (ADDY_TUNE seg1210): word boundaries of the statistical lattice.
// Included at the end of StatEngine.h. Everything here only changes node costs / node flags before the Viterbi pass, so
// with seg1210 = 0 the lattice is exactly the one of v1.2.9.
//
// The model's word and connection costs know parts of speech, not sentences: a particle in front of a short word is
// easily read as one longer noun (キャップ|トラベル for キャップと|ラベル, 床|煮物 for 床に|物), a verb whose particle was
// left out in speech as は + another verb (予定|は|行ってる for 予定|入ってる), and some word pairs that no sentence has
// (ってな|ん, 零|年) are cheap because both words are. Each rule below names a kind of boundary, not a sentence.
// Bits: 1 = a noun that swallowed the particle before the next word (とラベル), 2 = one that swallowed the particle after a
// word (会うと), 管理|人(ひと) and 結局|家, 4 = words that cannot stand next to each other, 8 = は + verb or one verb with は…,
// 16 = 派, 32 = 〜くて + noun, 64 = the collocation table, 128 = 〜た|みたい (Convert 7.12b, Dictionary::ApplySeg1210).

// Flags of a lattice node (Node::fl), read by ConnAt through FlagPen.
//   kFlHead: a noun whose first kana is a case particle (と / に / で / が) and whose rest is a word of its own
//            (トラベル = と|ラベル): dear right after another common noun, where the particle was typed.
//   kFlTail: a noun whose last kana is a particle and whose rest is a verb's plain form or a noun (アウト = 会う|と,
//            家出 = 家|で): dear right before a word that needs that particle.
//   kFlTailN: the same before any content word (用途 = 用|と).
//   kFlHito: 人 read ひと: never the second half of a compound (管理|人 for 管理費と).
#include "Collocation.h"

//   kFlPairN / P / V: the first word, the particle and the second word of a collocation (胃 + が + 痛い); the particle
//            nodes are copies that only a kFlPairN word can reach, so the bonus goes to that very pair of words.
//   kFlPairN0 / V0: the same without a particle (椅子 + 運んで).
//   kFlPairOne: a first word of one Kanji (歯, 物) is a copy too, entered only where a phrase can start: not after a noun,
//            a numeral, a prefix or an adverb (二|物, 受験|表, たいそう|服).
//   A compound that ends in the first word is the same word to the verb (語学力を伸ばす, 試作品の制作): it is flagged too.
//   kFlPlain / kFlHa: a predicate in its plain form or a noun, and 派 before a copula (早く起きる|派です, パン|派だった).
enum : uint16_t { kFlHead = 1, kFlTail = 2, kFlTailN = 4, kFlHito = 8, kFlPairN = 16, kFlPairP = 32, kFlPairV = 64, kFlPairN0 = 128, kFlPairV0 = 256, kFlPairOne = 512, kFlPlain = 1024, kFlHa = 2048 };

inline int StatLattice::FlagPen(uint16_t rid, uint16_t lid, uint16_t pf, uint16_t nf) const {
    // a word that makes the next noun the second half of a compound (二|物, 受験|表): a noun, a numeral, a prefix
    auto h1210 = [](uint16_t id) { return (id >= 1841 && id <= 1898) || (id >= 1920 && id <= 2055) || (id >= 2600 && id <= 2642) || (id >= 12 && id <= 28); };
    if (!(pf | nf)) return 0;
    int c = 0;
    if (nf & kFlPairP) { if (!(pf & (kFlPairN | kFlPairP))) return 200000; }
    if ((nf & kFlPairOne) && h1210(rid)) return 200000;
    if ((nf & kFlPairV) && (pf & kFlPairP)) c -= segPairBonus;
    else if ((nf & kFlPairV0) && (pf & kFlPairN0)) c -= segPairBonus0;
    const uint8_t g = _d->GroupOf(rid), h = _d->GroupOf(lid);
    if ((nf & kFlHa) && (pf & kFlPlain)) c -= h == MappedStatDict::G_NOUN_SUFFIX && g != MappedStatDict::G_VERB && g != MappedStatDict::G_AUX && g != MappedStatDict::G_ADJ ? 3000 : 6000;
    if (nf & (kFlHead | kFlHito)) {
        const bool plain = (rid >= 1851 && rid <= 1898) || (rid >= 1841 && rid <= 1849); // 名詞,一般 / サ変接続
        if (plain && (nf & kFlHead)) c += segHeadPen;
        if (plain && (nf & kFlHito)) c += 3000;
    }
    if (pf & (kFlTail | kFlTailN)) {
        const bool verb = lid >= 577 && lid <= 856 && !(lid >= 579 && lid <= 638);
        const bool pred = verb || h == MappedStatDict::G_ADJ || h == MappedStatDict::G_ADVERB;
        const bool noun = h == MappedStatDict::G_NOUN || h == MappedStatDict::G_SAHEN || h == MappedStatDict::G_NA_ADJ ||
                          h == MappedStatDict::G_ADV_NOUN || h == MappedStatDict::G_PRONOUN || h == MappedStatDict::G_PROPER;
        if (pred) c += segTailPen;
        else if (noun && (pf & kFlTailN)) c += segTailPen;
    }
    (void)g;
    return c;
}

inline void StatLattice::ApplySeg1210() {
    const size_t n = _reading.size();
    const std::wstring_view r(_reading);
    using D = MappedStatDict;
    auto at = [&](size_t p, std::wstring_view s) { return p + s.size() <= n && r.compare(p, s.size(), s) == 0; };
    auto any = [&](size_t p, std::initializer_list<std::wstring_view> l) { for (auto s : l) if (at(p, s)) return true; return false; };
    auto in = [](wchar_t c, std::wstring_view s) { return c && s.find(c) != std::wstring_view::npos; };
    auto ch = [&](size_t p) -> wchar_t { return p < n ? r[p] : 0; };
    auto pre = [&](size_t p, std::wstring_view s) { return p >= s.size() && r.compare(p - s.size(), s.size(), s) == 0; };
    auto sv = [&](const Node& nd) { return std::wstring_view(nd.surf, nd.surfLen); };
    auto isNoun = [&](uint16_t id) { return (id >= 1851 && id <= 1898) || (id >= 1841 && id <= 1849); };
    auto isVerb = [](uint16_t id) { return id >= 577 && id <= 856; };
    auto content = [&](const Node& nd) {
        const uint8_t g = _d->GroupOf(nd.lid);
        return g == D::G_NOUN || g == D::G_SAHEN || g == D::G_VERB || g == D::G_ADJ || g == D::G_NA_ADJ || g == D::G_PRONOUN ||
               g == D::G_ADV_NOUN || g == D::G_ADVERB;
    };
    // A common noun of two or more kana ends at p (名詞,一般 / サ変接続).
    auto nounEnds = [&](size_t p) {
        if (!p) return false;
        for (int k : _endAt[p]) {
            const Node& nd = _nodes[(size_t)k];
            if (nd.end - nd.start >= 2 && isNoun(nd.rid) && nd.wcost < 6500) return true;
        }
        return false;
    };
    const int b = seg1210;

    // bit 1 / 2: the flags.
    if (b & 3) {
        for (size_t p = 1; p < n; ++p) {
            for (int k : _beginAt[p]) {
                Node& nd = _nodes[(size_t)k];
                const size_t len = nd.end - nd.start;
                if (len < 2 || nd.source != SRC_DICT || !isNoun(nd.lid)) continue;
                if ((b & 1) && nd.wcost >= segHeadMin && in(r[p], L"とにでが")) {
                    for (int m : _beginAt[p + 1]) {
                        const Node& x = _nodes[(size_t)m];
                        if (x.source != SRC_DICT || !content(x) || x.wcost > 4900 || x.end < nd.end) continue;
                        if (x.end - x.start < 2 && !(isNoun(x.lid) && in(ch(x.end), L"をがはもにでとの、"))) continue;
                        nd.fl |= kFlHead; break;
                    }
                }
                if (b & 2) {
                    if (len == 2 && nd.lid == 1851 && nd.surfLen == 1 && nd.surf[0] == L'人' && r[p] == L'ひ') nd.fl |= kFlHito;
                    else if (len >= 3 && nd.wcost >= 3800 && in(r[nd.end - 1], L"とで")) {
                        for (int m : _beginAt[p]) {
                            const Node& x = _nodes[(size_t)m];
                            if (x.end != nd.end - 1 || x.source != SRC_DICT || x.wcost > 4000) continue;
                            const bool verbPlain = r[nd.end - 1] == L'と' && isVerb(x.rid) && in(r[x.end - 1], L"うくすつぬぶむぐる");
                            if (verbPlain) { nd.fl |= kFlTail; break; }
                        }
                        const std::wstring_view s = sv(nd);
                        if (s == L"用途" || s == L"家出") nd.fl |= kFlTailN;
                    }
                }
            }
        }
        if (b & 2) for (int k : _beginAt[0]) { Node& nd = _nodes[(size_t)k]; if (sv(nd) == L"家出") nd.fl |= kFlTailN; }
    }

    auto add = [&](size_t p, std::wstring_view rd, int pen, auto cond) {
        for (int k : _beginAt[p]) {
            Node& nd = _nodes[(size_t)k];
            if (nd.end - nd.start == rd.size() && nd.source != SRC_USER && nd.source != SRC_LEARN && cond(nd)) nd.wcost += pen;
        }
    };
    auto all = [](const Node&) { return true; };
    auto own = [](const Node& nd) { return nd.source != SRC_USER && nd.source != SRC_LEARN; };

    for (size_t p = 0; p < n; ++p) {
        const wchar_t c = r[p], pc = p ? r[p - 1] : 0;
        // bit 4: words that cannot stand next to each other.
        if (b & 4) {
            // …ってな before ん / に (結婚って|何だろう, お守りって|何個): the 何 of the question.
            if (c == L'っ' && at(p, L"ってな") && in(ch(p + 3), L"んに")) add(p, L"ってな", 5000, all);
            // 夜な only as 夜な夜な.
            if (c == L'よ' && at(p, L"よな") && !at(p + 2, L"よな")) add(p, L"よな", 5000, [&](const Node& nd) { return sv(nd) == L"夜な"; });
            // 半|に|近かった for 半日|かかった (not 三時半に近かった).
            if (c == L'は' && at(p, L"はんにちかか") && pc != L'じ')
                for (int k : _beginAt[p + 3]) { Node& nd = _nodes[(size_t)k]; if (own(nd) && nd.surfLen && nd.surf[0] == L'近') nd.wcost += 4000; }
            // 〜を|見ずに (never を|水に unless something goes into the water).
            if (c == L'み' && pc == L'を' && at(p, L"みずに") && !any(p + 3, { L"とか", L"とけ", L"とく", L"とい", L"いれ", L"つけ", L"つか", L"ひた", L"さら", L"くわえ", L"まぜ", L"なが", L"うか", L"しず", L"おと", L"ぬら", L"もど", L"くぐ", L"たら", L"かえ" }))
                add(p, L"みず", 1000, [&](const Node& nd) { return sv(nd) == L"水"; });
            // 〜のが|難点, not 何点 (何点 asks: 何点|ですか, 何点|取った).
            if (c == L'な' && at(p, L"なんてん") && pre(p, L"のが") && !any(p + 4, { L"か", L"ですか", L"くらい", L"ぐらい", L"と" }))
                add(p, L"なん", 1500, [&](const Node& nd) { return sv(nd) == L"何"; });
            // <数><助数詞>|だって (歩いて五分だって): the copula, not 立って.
            if (c == L'だ' && at(p, L"だって")) {
                bool counter = false;
                for (int k : _endAt[p]) { const uint16_t id = _nodes[(size_t)k].rid; if ((id >= 2011 && id <= 2018) || (id >= 2043 && id <= 2055)) { counter = true; break; } }
                if (counter) add(p, L"だっ", 2500, [&](const Node& nd) { return isVerb(nd.lid); });
            }
            // <noun or adverb>|きた at the end (大勢|来た, 返事|来たよ): 北 needs a particle before it (駅の|北).
            if (c == L'き' && at(p, L"きた") && p && !in(pc, L"のはがをにへともやら、。！？") &&
                (p + 2 == n || in(ch(p + 2), L"。、！？よね") || any(p + 2, { L"んだ", L"から", L"けど", L"とき", L"ので", L"って" })))
                add(p, L"きた", 1500, [&](const Node& nd) { return sv(nd) == L"北"; });
            // 零|年 for 例年.
            if (c == L'れ' && at(p, L"れいねん")) add(p, L"れい", 2500, [&](const Node& nd) { return sv(nd) == L"零" || sv(nd) == L"0"; });
            // <shop>や|さん: 屋 (や lists nouns, さん follows a name).
            if (c == L'や' && at(p, L"やさん") && nounEnds(p) && (p + 3 == n || in(ch(p + 3), L"はがのにもでへをと、。！？") || at(p + 3, L"から") || at(p + 3, L"まで")))
                add(p, L"や", 1500, [&](const Node& nd) { return nd.lid == 274; });
            // 何|かかった for 何か|買った: かかる takes が.
            if (c == L'か' && pre(p, L"なに") && any(p, { L"かかっ", L"かかり", L"かかる", L"かから", L"かかお" }))
                for (int k : _beginAt[p]) { Node& nd = _nodes[(size_t)k]; if (own(nd) && isVerb(nd.lid) && nd.end - nd.start >= 3) nd.wcost += 3000; }
            // 歳 without a number (移住者に|最大).
            if (c == L'さ' && at(p, L"さいだい")) add(p, L"さい", 3000, [&](const Node& nd) { return nd.lid >= 2011 && nd.lid <= 2018; });
            // も|生みた for もう|見た.
            if (c == L'う' && pc == L'も' && at(p, L"うみ") && !in(p >= 2 ? r[p - 2] : 0, L"ど"))
                add(p, L"うみ", 2500, [&](const Node& nd) { return isVerb(nd.lid); });
            // 混同|地 for 今度|うち.
            if (c == L'こ' && at(p, L"こんどうち")) add(p, L"こんどう", 4000, all);
            // こう|べ (…しようべ) for 神戸.
            if (c == L'べ' && pre(p, L"こう") && p + 1 < n && !in(ch(p + 1), L"。、！？"))
                add(p, L"べ", 3000, [&](const Node& nd) { return nd.lid == 425; });
            // 〜て|から|買う, not 〜て|からかう.
            if (c == L'か' && (pc == L'て' || pc == L'で') && any(p, { L"からかう", L"からかっ", L"からかい", L"からかお" }))
                for (int k : _beginAt[p]) { Node& nd = _nodes[(size_t)k]; if (own(nd) && isVerb(nd.lid) && nd.end - nd.start == 4) nd.wcost += 2500; }
        }
        // bit 32: 形容詞 〜く + a noun starting with て: 〜くて (濃くて|前が, 狭くて|荷物を).
        if ((b & 32) && c == L'て' && pc == L'く') {
            bool adj = false;
            for (int k : _endAt[p]) { const uint16_t id = _nodes[(size_t)k].rid; if ((id >= 2454 && id <= 2458) || id == 2472) { adj = true; break; } }
            if (adj) {
                for (int k : _beginAt[p]) {
                    Node& nd = _nodes[(size_t)k];
                    if (nd.end - nd.start < 3 || nd.source != SRC_DICT || !(nd.lid >= 1851 && nd.lid <= 1898)) continue;
                    if (sv(nd) == L"手前") nd.wcost += 2500; else nd.wcost += 600;
                }
            }
        }
        // bit 16: は right before a copula is 派 (早く起きる|派です, 冬は断然鍋|派だった): neither the topic particle nor 歯 / 葉 / 肌
        // stands between a plain form (or a noun) and です. The bonus sits on the connection (FlagPen), so the word before must
        // really be such a form.
        if ((b & 16) && c == L'は' && p) {
            const bool cop = any(p + 1, { L"です", L"でした", L"でしょ", L"だった", L"だから", L"だけど", L"だよ", L"だね", L"だし", L"だわ", L"だっけ", L"なので", L"なんだ", L"なんです", L"なんで" }) ||
                             ((at(p + 1, L"だ") || at(p + 1, L"かな")) && (p + 2 == n || in(ch(p + 2), L"。、！？な")));
            if (cop) {
                bool ha = false;
                for (int k : _beginAt[p]) {
                    Node& nd = _nodes[(size_t)k];
                    if (nd.end == p + 1 && sv(nd) == L"派" && (nd.lid == 1949 || nd.lid == 1851)) { nd.fl |= kFlHa; ha = true; }
                }
                if (ha) for (int k : _endAt[p]) {
                    Node& nd = _nodes[(size_t)k];
                    if (nd.source != SRC_DICT || nd.end - nd.start < 2 || !nd.surfLen) continue;
                    const wchar_t l = nd.surf[nd.surfLen - 1];
                    const uint8_t g = _d->GroupOf(nd.rid);
                    if ((isVerb(nd.rid) && in(l, L"うくぐすつぬぶむる")) || (g == D::G_ADJ && l == L'い') || nd.rid == 152 || nd.rid == 83 || nd.rid == 204 ||
                        nd.rid == 142 || nd.rid == 143 || (g == D::G_VERB && in(l, L"うくぐすつぬぶむる")) ||
                        (isNoun(nd.rid) && nd.wcost < 6000 && !at(p + 1, L"なん"))) // (お通しは|何ですか)
                        nd.fl |= kFlPlain;
                }
            }
        }
        // bit 8: は + a verb, or one verb starting with は.
        if ((b & 8) && c == L'は' && p) {
            // <noun> 入って / 入ってる / 入った: the が / に of 入る is dropped in speech (予定入ってる, 温泉入ってきた), while は + 行って /
            // 言って after such a noun is rare. Not after a person (母は言って), a place one goes to (病院は行った) or a time word.
            if (at(p, L"はいっ") && in(ch(p + 3), L"てたちと") && nounEnds(p) && !in(pc, L"にがをでもへの")) {
                static constexpr std::wstring_view kGo[] = {
                    L"びょういん", L"がっこう", L"かいしゃ", L"しごと", L"ばいと", L"バイト", L"はいしゃ", L"としょかん", L"かいもの", L"りょこう", L"といれ", L"トイレ",
                    L"すーぱー", L"スーパー", L"さんぽ", L"びよういん", L"ぎんこう", L"やくしょ", L"こうえん", L"じっか", L"うみ", L"やま", L"えいが", L"えいがかん", L"らいぶ",
                    L"ライブ", L"かいがい", L"がいこく", L"いちど", L"にど", L"さんど", L"なんど", L"いっかい", L"じゅぎょう", L"ぶかつ", L"じゅく", L"せんせい", L"しゃちょう", L"ぶちょう",
                    L"かちょう", L"てんいん", L"いしゃ", L"ともだち", L"おかあさん", L"おとうさん", L"はは", L"ちち", L"つま", L"おっと", L"むすこ", L"むすめ", L"あね", L"あに", L"おとうと",
                    L"いもうと", L"こども", L"ひと", L"かれ", L"かのじょ", L"わたし", L"ぼく", L"おれ", L"さん", L"くん", L"ちゃん", L"さま", L"たち", L"しゃ", L"いん", L"こくみん", L"ほんにん",
                    L"じぶん", L"だれ", L"どこ", L"なに", L"これ", L"それ", L"あれ", L"きゃく", L"しちょう", L"しゅしょう", L"だいとうりょう", L"おや", L"かぞく", L"せいふ", L"きしゃ", L"けいさつ",
                    L"こんかい", L"ぜんかい", L"まえ", L"さき", L"つぎ", L"ほか", L"いがい", L"いない", L"ところ", L"ばあい", L"うち", L"なか", L"あと", L"とき" };
                bool go = false;
                for (auto s : kGo) if (pre(p, s)) { go = true; break; }
                if (!go) add(p, L"はいっ", -2200, [&](const Node& nd) { return isVerb(nd.lid) && sv(nd) == L"入っ"; });
            }
            // お風呂入る, たくさん入る: は + いる.
            if (at(p, L"はいる") && (pre(p, L"ふろ") || pre(p, L"おんせん") || pre(p, L"プール") || pre(p, L"ぷーる") || pre(p, L"たくさん") || pre(p, L"こたつ") || pre(p, L"サウナ") || pre(p, L"さうな")))
                add(p, L"はいる", -2200, [&](const Node& nd) { return isVerb(nd.lid) && sv(nd) == L"入る"; });
            // <thing>は|要りますか: 入る without a particle only after a bath, a pool ...
            if (any(p, { L"はいります", L"はいりません" }) && nounEnds(p) && !in(pc, L"にがをでもへらて") &&
                !(pre(p, L"ふろ") || pre(p, L"おんせん") || pre(p, L"プール") || pre(p, L"ぷーる") || pre(p, L"こたつ") || pre(p, L"サウナ") || pre(p, L"さうな") || pre(p, L"ほけん") || pre(p, L"ぶかつ")))
                add(p, L"はいり", 800, [&](const Node& nd) { return isVerb(nd.lid); });
            // は + しれ(ない / た / る): 走れ (しれ = 知れる stands after か / 得体の / 気が).
            if (at(p, L"はしれ") && in(ch(p + 3), L"なるばたま"))
                for (int k : _beginAt[p + 1]) { Node& nd = _nodes[(size_t)k]; if (own(nd) && nd.end == p + 3 && isVerb(nd.lid)) nd.wcost += 1500; }
            // 最近|はまって: 待って takes an object or a place.
            if (any(p, { L"はまって", L"はまった", L"はまっち" }) && (pre(p, L"さいきん") || pre(p, L"いま") || pre(p, L"すっかり") || pre(p, L"まえから") || pre(p, L"さっかー") || pre(p, L"げーむに") || pre(p, L"に")))
                add(p + 1, L"まっ", 1000, [&](const Node& nd) { return isVerb(nd.lid) && sv(nd) == L"待っ"; });
            // だと|は|知らなかった, 以外に|は|知らされません.
            if (at(p, L"はしら")) {
                const bool quote = pc == L'と' && p >= 2 && in(r[p - 2], L"だたるいなん");
                const bool neg = pc == L'に' && any(p + 3, { L"され", L"せ" }) &&
                                 (any(p + 5, { L"な", L"ま", L"ず" }) || any(p + 4, { L"ず", L"な", L"て" }));
                if (quote || neg) add(p, L"はしら", 2000, [&](const Node& nd) { return isVerb(nd.lid); });
            }
            // 夜は|混んでいる: 運ぶ takes を.
            if (at(p, L"はこんで") && in(ch(p + 4), L"いるま") &&
                (pre(p, L"よる") || pre(p, L"あさ") || pre(p, L"ひる") || pre(p, L"ゆうがた") || pre(p, L"へいじつ") || pre(p, L"しゅうまつ") || pre(p, L"きゅうじつ") || pre(p, L"どにち") || pre(p, L"ようび") || pre(p, L"じかん")))
                add(p, L"はこん", 2000, [&](const Node& nd) { return isVerb(nd.lid); });
        }
    }
}

// bit 64: the collocation table in the lattice. A row says that two words belong together (胃 + が + 痛い, 椅子 + を +
// 運ぶ, 服 + が + 似合う). Until now it only chose between spellings of the two clauses the segmentation had already
// found; here the pair also speaks for the word boundaries: where the reading has the first word, an allowed particle (or
// none: 服似合う) and a form of the second, that very pair of nodes costs segPairBonus (segPairBonus0) less.
// segPairMask: 1 = no rows whose second word is Kana, 2 = no formal noun as the first word, 4 = nor as the second one,
// 8 = also where the plain path already has the first word (then it only chooses the second). Default 15.
inline bool StatLattice::ApplyPairs1210() {
    bool flagged = false;
    const size_t n = _reading.size();
    const std::wstring_view r(_reading);
    const CollocationTable& tab = CollocationTable::Get();
    static constexpr std::wstring_view kPart[] = { L"", L"を", L"が", L"に", L"で", L"は", L"も", L"の", L"と", L"へ", L"から", L"まで", L"より", L"や",
        L"には", L"では", L"とは", L"へは", L"にも", L"でも", L"からは", L"までは" };
    static constexpr std::wstring_view kBase[] = { L"", L"を", L"が", L"に", L"で", L"は", L"も", L"の", L"と", L"へ", L"から", L"まで", L"より", L"や",
        L"に", L"で", L"と", L"へ", L"に", L"で", L"から", L"まで" };
    auto allowed = [](const wchar_t* particles, std::wstring_view base) {
        std::wstring_view spec(particles);
        if (spec.empty()) return true;
        bool obj = false;
        size_t pos = 0;
        while (pos <= spec.size()) {
            size_t slash = spec.find(L'/', pos);
            if (slash == std::wstring_view::npos) slash = spec.size();
            std::wstring_view p = spec.substr(pos, slash - pos);
            if (p == L"-" ? base.empty() : p == base) return true;
            if (p == L"を" || p == L"が") obj = true;
            pos = slash + 1;
        }
        return obj && (base.empty() || base == L"は" || base == L"も");
    };
    auto isNoun1210 = [](uint16_t id) { return id >= 1841 && id <= 1898; };
    struct PNode { size_t s, e; };
    std::vector<PNode> parts; // the particle spans to copy
    std::vector<std::pair<int, uint16_t>> ones; // first words of one Kanji: copied, see kFlPairOne
    for (size_t s = 0; s < n; ++s) {
        uint32_t lens = 0; // the lengths the lattice has a word of, here
        for (int m : _beginAt[s]) { const size_t l = _nodes[(size_t)m].end - s; if (l <= 12) lens |= 1u << l; }
        for (size_t len = 1; s + len < n && len <= 12; ++len) {
            if (!(lens >> len & 1)) continue;
            const std::wstring_view ar = r.substr(s, len);
            const std::vector<uint32_t>* pr = tab.PrefixRowsOf(ar);
            const std::vector<uint32_t>* lr = tab.LemmaRowsOf(ar);
            if (!pr && !lr) continue;
            if (len == 1 && s > 0 && std::wstring_view(L"のはがをにでともへやてた、。！？").find(r[s - 1]) == std::wstring_view::npos) continue;
            const size_t e = s + len;
            // A clause that is a buzzword as a whole (回線 for かいせん, 蛙化 for かえるか) stays with the rules that know it.
            auto banned = [&](size_t a, size_t z) {
                if (isBuzzword) for (size_t l = std::max<size_t>(z - a, 2); l <= 10 && a + l <= n; ++l) if (isBuzzword(r.substr(a, l))) return true;
                return false;
            };
            // The plain path has a particle where this word has its first kana (今朝|は|医者に): a pair never swallows it (歯医者).
            if (len > 1 && s > 0 && _pathBeg[s] >= 0) {
                const Node& pn = _nodes[(size_t)_pathBeg[s]];
                if (pn.end == s + 1 && _d->GroupOf(pn.lid) == MappedStatDict::G_PARTICLE && _pathEnd[e] >= 0 && _nodes[(size_t)_pathEnd[e]].start == s + 1) continue;
            }
            // A time word modifies any noun, so what its homophone goes with says nothing (昨日の|障害 / 機能の障害).
            bool timeWord = false;
            std::wstring_view timeSurf;
            for (int m : _beginAt[s]) {
                const Node& nd = _nodes[(size_t)m];
                if (nd.end == e && nd.lid >= 1909 && nd.lid <= 1918 && nd.wcost < 5000 && nd.source == SRC_DICT) { timeWord = true; timeSurf = std::wstring_view(nd.surf, nd.surfLen); break; }
            }
            const std::wstring_view rest = r.substr(e);
            int opt[8]; int nopt = 0; // the particles the reading allows here
            for (int k = 0; k < (int)(sizeof(kPart) / sizeof(kPart[0])) && nopt < 8; ++k)
                if (rest.size() > kPart[k].size() && rest.substr(0, kPart[k].size()) == kPart[k]) opt[nopt++] = k;
            auto pair = [&](const wchar_t* asz, std::wstring_view br, std::wstring_view bs, const wchar_t* particles, wchar_t klass) {
                const std::wstring_view as(asz);
                if (timeWord && as != timeSurf) return;
                for (int o = 0; o < nopt; ++o) {
                    const int k = opt[o];
                    const std::wstring_view b = rest.substr(kPart[k].size());
                    if (b.size() < br.size() || b.substr(0, br.size()) != br) continue;
                    if (klass && (b.size() == br.size() || !CollocationTable::ConjOk(klass, b.substr(br.size()), br.size()))) continue;
                    if (len == 1 && k == 0) continue;
                    if (!allowed(particles, kBase[k])) continue;
                    if (Universal1210(br, klass)) continue;
                    if (ar == L"もと" && br.substr(0, 2) == L"もど") continue; // 元に戻す: rule G41 weighs it against データを|基に
                    if (klass && kBase[k] == L"を" && CollocationTable::IsGodanPotential(klass, b.substr(br.size()))) continue;
                    if ((segPairMask & 1) && br == bs) continue;
                    if (!klass && k == 0 && (bs.size() == 1 || as.size() == 1)) continue; // a suffix / a prefix (使用|料, 全|児童)
                    if ((segPairMask & 2) && Formal1210(ar)) continue;
                    if ((segPairMask & 4) && !klass && Formal1210(br)) continue;
                    const size_t q = e + kPart[k].size();
                    bool sameN = false;
                    if (_pathEnd[e] >= 0 && (q == e || _pathEnd[q] >= 0)) {
                        const Node& pn = _nodes[(size_t)_pathEnd[e]];
                        if (pn.start == s && std::wstring_view(pn.surf, pn.surfLen) == as) { sameN = true; if (!(segPairMask & 8)) continue; }
                        else if (pn.start < s && _d->GroupOf(pn.lid) != MappedStatDict::G_PARTICLE &&
                                 !(s - pn.start == 1 && std::wstring_view(L"とにでがはもをのへ").find(r[pn.start]) != std::wstring_view::npos)) continue;
                    }
                    bool anyV = false, anyN = false;
                    for (int pass = 0; pass < 2; ++pass) {
                        if (pass && (!(anyV && anyN) || banned(s, e) || banned(q, q + br.size()))) { anyV = false; break; }
                        for (int m : _beginAt[q]) {
                            Node& nd = _nodes[(size_t)m];
                            const std::wstring_view sf(nd.surf, nd.surfLen);
                            const size_t rl = nd.end - nd.start;
                            const bool ok = (rl >= br.size() && sf.size() >= bs.size() && sf.substr(0, bs.size()) == bs) ||
                                            (rl < br.size() && sf.size() < bs.size() && bs.substr(0, sf.size()) == sf && bs.substr(sf.size()) == br.substr(rl));
                            if (!ok) continue;
                            anyV = true;
                            if (pass) nd.fl |= k ? kFlPairV : kFlPairV0;
                        }
                        for (int m : _beginAt[s]) {
                            Node& nd = _nodes[(size_t)m];
                            if (nd.end != e || std::wstring_view(nd.surf, nd.surfLen) != as || (nd.fl & kFlPairOne) || nd.source == SRC_USER || nd.source == SRC_LEARN) continue;
                            anyN = true;
                            if (pass) {
                                if (as.size() >= 2 || sameN) nd.fl |= k ? kFlPairN : kFlPairN0;
                                else { bool h = false; for (auto& x : ones) if (x.first == m) { x.second |= k ? kFlPairN : kFlPairN0; h = true; } if (!h) ones.push_back({ m, (uint16_t)(k ? kFlPairN : kFlPairN0) }); }
                            }
                        }
                        if (pass) for (int m : _endAt[e]) {
                            Node& nd = _nodes[(size_t)m];
                            if (nd.start >= s || nd.source != SRC_DICT || nd.surfLen <= as.size() || !isNoun1210(nd.lid)) continue;
                            if (s - nd.start == 1 && std::wstring_view(L"とにでがはもをのへ").find(r[nd.start]) != std::wstring_view::npos) continue; // 出だし = で|だし
                            if (std::wstring_view(nd.surf + nd.surfLen - as.size(), as.size()) == as) nd.fl |= k ? kFlPairN : kFlPairN0;
                        }
                    }
                    if (anyV && anyN) flagged = true;
                    if (anyV && anyN && k) {
                        bool have = false;
                        for (const PNode& x : parts) if (x.s == e && x.e == q) { have = true; break; }
                        if (!have) parts.push_back({ e, q });
                    }
                }
            };
            if (!nopt) continue;
            // (most rows are out by the first kana of their second word)
            wchar_t nx[8];
            for (int o = 0; o < nopt; ++o) nx[o] = rest[kPart[opt[o]].size()];
            auto may = [&](const wchar_t* br) { for (int o = 0; o < nopt; ++o) if (nx[o] == br[0]) return true; return false; };
            if (lr) for (uint32_t i : *lr) { const AddyCollocLemma& w = kAddyCollocLemmas[i]; if (may(w.sr)) pair(w.as, w.sr, w.ss, w.particles, w.klass); }
            if (pr) for (uint32_t i : *pr) { const AddyCollocation& w = kAddyCollocations[i]; if (may(w.br)) pair(w.as, w.br, w.bs, w.particles, 0); }
        }
    }
    for (const auto& x : ones) {
        const Node nd = _nodes[(size_t)x.first];
        Add(nd.start, nd.end - nd.start, nd.surf, nd.surfLen, nd.lid, nd.rid, nd.wcost, SRC_DICT);
        _nodes.back().fl = (uint16_t)(nd.fl | x.second | kFlPairOne);
    }
    // copies of the particle nodes between the two words (as one node, には, or one after the other, に|は)
    std::vector<int> src;
    for (const PNode& x : parts)
        for (size_t a = x.s; a < x.e; ++a)
            for (int m : _beginAt[a]) {
                const Node& nd = _nodes[(size_t)m];
                if (nd.end > x.e || nd.source != SRC_DICT || _d->GroupOf(nd.lid) != MappedStatDict::G_PARTICLE) continue;
                if (nd.surfLen != nd.end - nd.start || r.substr(nd.start, nd.surfLen) != std::wstring_view(nd.surf, nd.surfLen)) continue;
                if (std::find(src.begin(), src.end(), m) == src.end()) src.push_back(m);
            }
    for (int m : src) {
        const Node nd = _nodes[(size_t)m];
        Add(nd.start, nd.end - nd.start, nd.surf, nd.surfLen, nd.lid, nd.rid, nd.wcost, SRC_DICT);
        _nodes.back().fl = kFlPairP;
    }
    return flagged;
}

// The best path without the pairs first. Where that path already has the first word and ends its particle at the same
// place, the second word's spelling is left to rule G41 of PolishTopCandidate, which reads the same table and knows more of
// the sentence; so is a first word that is the head of a longer noun there (展覧|会, 労働|時間) - but not one behind an
// absorbed particle (床|煮物 for 床|に|物). Called by Build instead of its Forward(). (segPairMask 8 drops the first of the two.)
inline void StatLattice::DecodePairs1210() {
    Forward();
    if (_best >= kInf) return;
    _pathEnd.assign(_reading.size() + 1, -1);
    _pathBeg.assign(_reading.size() + 1, -1);
    for (int k = _bestLast; k >= 0; k = _nodes[(size_t)k].prev) { _pathEnd[_nodes[(size_t)k].end] = k; _pathBeg[_nodes[(size_t)k].start] = k; }
    for (int k = _bestLast; k >= 0; k = _nodes[(size_t)k].prev) // a user / learned word keeps its sentence as it is
        if (_nodes[(size_t)k].source == SRC_USER || _nodes[(size_t)k].source == SRC_LEARN) return;
    if (!ApplyPairs1210()) return;
    size_t from = _reading.size(); // nothing before the first flagged word changes
    for (const Node& nd : _nodes) if (nd.fl & (kFlPairN | kFlPairP | kFlPairV | kFlPairN0 | kFlPairV0)) from = std::min<size_t>(from, nd.start);
    Forward(from);
}

// Nouns any clause can modify, and their homophones (方 / 肩, 後 / 跡, 者 / 物): a pair says little there.
inline bool StatLattice::Formal1210(std::wstring_view r) {
    static constexpr std::wstring_view k[] = { L"あと", L"とき", L"こと", L"もの", L"ところ", L"ため", L"ほう", L"はず", L"わけ", L"まえ", L"うち", L"かた", L"ひと", L"ひ", L"よう", L"なか", L"さい", L"うえ", L"した", L"ほか", L"いま", L"とし", L"つき" };
    for (auto w : k) if (r == w) return true;
    return false;
}

// A verb that goes with any noun (ある, する, なる, いる, できる, ない) says nothing about the word before it.
inline bool StatLattice::Universal1210(std::wstring_view br, wchar_t klass) {
    if (klass == L'r') return br == L"あ" || br == L"な" || br == L"や";
    if (klass == L'i') return br == L"な" || br == L"い" || br == L"よ";
    if (klass == L'1') return br == L"い" || br == L"でき";
    if (klass == L'w') return br == L"い" || br == L"あ";
    static constexpr std::wstring_view kStems[] = { L"ある", L"あり", L"あっ", L"あれ", L"あろ", L"ない", L"なか", L"なく", L"なけ", L"なる", L"なり", L"なっ",
        L"なら", L"なれ", L"なろ", L"する", L"して", L"した", L"しま", L"しな", L"いる", L"いて", L"いた", L"いま", L"いな", L"でき", L"いっ", L"いい", L"いう" };
    for (auto st : kStems) if (br.size() >= st.size() && br.substr(0, st.size()) == st && !(st.size() == 2 && br.size() > 4)) return true;
    return false;
}
