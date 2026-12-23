#pragma once
// Addy IME v1.2.1 - collocation table (v1.2.3: lemma rows, relaxed particles, noun-modifying verbs, sentence scope).
//
// A word-frequency model (and MS-IME's whole-sentence conversion) picks the more frequent homophone whatever
// stands next to it: 経費を生産, 口座を開く -> 講座を開く, 雪が振って, 歯を -> 葉を磨いた. This table lists word pairs
// that belong together ("経費 + 精算", "歯 + 磨") so the neighbouring word decides.
//
// Data: dict/src/colloc_v121_*.tsv and colloc_v123_*.tsv, compiled by dict/src/build_v123_colloc.py into
//   CollocationData.inc       prefix rows { reading A, spelling A, reading prefix B, spelling prefix B, particles, dir }
//   CollocationLemmaData.inc  lemma rows  { reading A, spelling A, stem reading B, stem spelling B, particles, dir, class }
// A lemma row names a verb / い-adjective by its stem and conjugation class; the engine recognises the conjugated
// forms itself (写真 + 撮る: 撮った, 撮って, 撮り直す, 撮れば, 撮ろう ...), where v1.2.1 needed one prefix row per form.
// Uses while converting clause by clause (see DictionaryEngine::PolishTopCandidate, rule G41):
//   first word  : the clause reads A + particle and the NEXT clause starts with B         -> spelling A + particle
//   second word : the converted text so far ends with spelling A + particle (+ a short gap)
//                 and the clause starts with B                                             -> spelling B + the rest
//   v1.2.3 modifier : the clause is a verb form of B and the NEXT clause is the noun A (泊まった|宿は, 弾く|曲を)
//   v1.2.3 sentence : a row marked '*' applies wherever its two words stand in the same sentence

#include <cstdint>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

struct AddyCollocation {
    const wchar_t* ar;        // reading of the first word (Hiragana)
    const wchar_t* as;        // its spelling
    const wchar_t* br;        // reading prefix of the second word (Hiragana, 2+ characters)
    const wchar_t* bs;        // the spelling that replaces that prefix
    const wchar_t* particles; // "/"-separated particles allowed in between ("-" = none, "*" = sentence scope); "" = default set
    uint8_t dir;              // 1 = decides the first word, 2 = the second, 3 = both; +4 = a lemma row covers the pair too;
                              // +8 = v1.2.3 row (no v1.2.1 topic forms: sentence scope only with '*')
};

struct AddyCollocLemma {
    const wchar_t* ar;        // reading of the first word (Hiragana)
    const wchar_t* as;        // its spelling
    const wchar_t* sr;        // reading of the second word's stem (と of とる, かえ of かえる, あつ of あつい)
    const wchar_t* ss;        // spelling of that stem (撮, 替え, 暑)
    const wchar_t* particles;
    uint8_t dir;
    wchar_t klass;            // k g s t n b m r w = 五段 row, K = 行く, 1 = 一段, i = い-adjective
};

inline const AddyCollocation kAddyCollocations[] = {
    { L"", L"", L"", L"", L"", 0 }, // sentinel: the table is never empty
#include "CollocationData.inc"
};

inline const AddyCollocLemma kAddyCollocLemmas[] = {
    { L"", L"", L"", L"", L"", 0, L'-' }, // sentinel
#include "CollocationLemmaData.inc"
};

// v1.2.3 switches (public so the simulator can measure each one).
struct CollocationOptions {
    bool lemma = true;          // lemma rows
    bool relaxParticles = true; // a row for を / が also holds without the particle and with は / も (写真撮って, 犬は飼って)
    bool modifier = true;       // verb + the noun it modifies (泊まった|宿)
    bool star = true;           // '*' rows: sentence scope
    // v1.2.7 (set per call by the engine from ADDY_TUNE homo127):
    bool topicTte = false;      // って after a noun is the topic marker は (冷蔵庫って|重い = 冷蔵庫は重い)
    bool honorific = false;     // さん / 様 / ちゃん / くん between the noun and its particle (獣医さんを|呼んだ)
    bool commaAny = false;      // a comma in place of the particle (試合、勝った)
    // v1.2.8 (set per call by the engine from ADDY_TUNE homo128):
    bool numeralCounter = false; // a one-Kanji word after a numeral is a counter of its own (九時|以降, 三針|縫った)
    bool starSuru = false;       // '*' rows: A + する-forms (洗濯したら … 縮んだ), the partner + copula (債券だ), the partner
                                 // verb written with a homophone Kanji by the whole-sentence conversion (努めます for 務め)
    bool suruLink = false;       // A + する right before the noun B stands for A + の / A B (辞職する|意向, 証明する|書類)
    bool explicitParticles = false; // particles a row names that are not in the default set (過度な, 主将として, 門には)
    bool longestMatch = false;   // a lemma row with a longer stem beats a shorter prefix row (はりかえ 張り替え, not はり 貼り)
    bool aruTeiru = false;       // あっている / あってる / あってた are never ある (サイズは|合っている)
    bool verbGap = false;        // a verb between A + particle and B takes A (お金を|借りる|ために is not 貯め)
    bool honorPrefix = false;    // ご / お before the first word (ごふほうに|せっし = ご + 訃報 + 接し)
    bool okuriVariant = false;   // the text so far writes the first word with less okurigana (締切 for 締め切り)
    // v1.2.8 G4 (set per call by the engine from ADDY_TUNE howto128):
    bool howtoNo = false;        // bit 1: N の + the 連用形 of V + かた (天ぷらの揚げ方, 布団の干し方) is N を V: a lemma row
                                 // for を (or the default set) holds with の there, for the first word and the second
    bool kanaNoPotential = false; // bit 8: a lemma row that writes its verb in Kana (時間 + かかる) does not take the
                                 // godan potential form: かかれ|ている is 書かれている, not かかる
    // v1.2.9 P8 (set per call by the engine from ADDY_TUNE colx129):
    bool teMorau = false;        // bit 1: とってもらう is 撮って / 取って + もらう, not the adverb とっても
    // v1.2.9 (seg129 bit 1, set per call by the engine): a prefix row whose B is a whole noun takes only a rest that
    // can follow a noun (駅の|ちかくの is not 地下くの). nullptr = no check. Args: reading B, spelling B, the rest.
    bool (*nounRestOk)(const void* ctx, std::wstring_view br, std::wstring_view bs, std::wstring_view rest) = nullptr;
    const void* nounRestCtx = nullptr;
};
inline CollocationOptions gCollocationOptions;

class CollocationTable {
public:
    static const CollocationTable& Get() {
        static const CollocationTable table;
        return table;
    }

    size_t Size() const { return _count; }
    size_t LemmaSize() const { return _lemCount; }

    // The clause `reading` is "A + particle" and the next clause starts with B: returns spelling A + particle.
    // `lightPartner` (optional) = the deciding word is ある / ない / なる / する / いる / できる: these go with any
    // noun (自信がある / 地震がある), so the caller lets them fill in an unconverted word but not replace one Kanji
    // word by another. (火を|つける, 機嫌が|いい are specific enough and do replace.)
    // v1.2.7: `otherSpelling` (optional) = another row for the same reading A and the same next clause names a
    // different spelling of A (自信が|ある / 地震が|ある): the table itself cannot decide.
    bool DecideFirst(const std::wstring& reading, const std::wstring& nextClause, std::wstring& out,
                     bool* lightPartner = nullptr, bool* otherSpelling = nullptr) const {
        if (otherSpelling) {
            *otherSpelling = false;
            if (!DecideFirst(reading, nextClause, out, lightPartner)) return false;
            const size_t maxAr = _maxAr > _maxLemAr ? _maxAr : _maxLemAr;
            const size_t maxLen = reading.size() < maxAr ? reading.size() : maxAr;
            for (size_t len = maxLen; len >= 1 && !*otherSpelling; --len) {
                std::wstring_view rest = std::wstring_view(reading).substr(len), base;
                const bool stdPart = SplitParticle(SkipHonorificKana(rest), base);
                if (!stdPart && !ExtraRestPossible(rest)) continue;
                const std::wstring_view key = std::wstring_view(reading).substr(0, len);
                auto differs = [&](const wchar_t* as) { return std::wstring(as).append(rest) != out; };
                auto it = _byAr.find(key);
                if (it != _byAr.end()) {
                    for (uint32_t idx : it->second) {
                        const AddyCollocation& e = kAddyCollocations[idx];
                        if (!(e.dir & 1) || !FirstParticleOk(stdPart, base, rest, e.particles, e.as, e.bs, !(e.dir & 4))) continue;
                        std::wstring_view br(e.br);
                        if (nextClause.size() >= br.size() && std::wstring_view(nextClause).substr(0, br.size()) == br &&
                            differs(e.as)) { *otherSpelling = true; break; }
                    }
                }
                auto lt = _lemByAr.find(key);
                if (!*otherSpelling && gCollocationOptions.lemma && lt != _lemByAr.end()) {
                    for (uint32_t idx : lt->second) {
                        const AddyCollocLemma& e = kAddyCollocLemmas[idx];
                        if (!(e.dir & 1) || !LemmaFirstParticleOk(e, stdPart, base, rest, nextClause)) continue;
                        if (LemmaStarts(e, nextClause) && differs(e.as)) { *otherSpelling = true; break; }
                    }
                }
            }
            return true;
        }
        if (lightPartner) *lightPartner = false;
        if (reading.empty() || nextClause.size() < 2) return false;
        // v1.2.4: a clause that is one particle kana is the particle, not 歯 / 蚊 / 荷 (お茶|は|かたくて).
        if (reading.size() == 1 && std::wstring_view(L"はがをにでものとへやか").find(reading[0]) != std::wstring_view::npos) return false;
        const size_t maxAr = _maxAr > _maxLemAr ? _maxAr : _maxLemAr;
        const size_t maxLen = reading.size() < maxAr ? reading.size() : maxAr;
        for (size_t len = maxLen; len >= 1; --len) {
            std::wstring_view rest = std::wstring_view(reading).substr(len);
            std::wstring_view base;
            const bool stdPart = SplitParticle(SkipHonorificKana(rest), base);
            if (!stdPart && !ExtraRestPossible(rest)) continue;
            const std::wstring_view key = std::wstring_view(reading).substr(0, len);
            auto it = _byAr.find(key);
            if (it != _byAr.end()) {
                for (uint32_t idx : it->second) {
                    const AddyCollocation& e = kAddyCollocations[idx];
                    // (+4: the lemma row, which checks the conjugation, takes the relaxed particles:
                    //  かたは|おもしろい is not 肩が + 重…)
                    if (!(e.dir & 1) || !FirstParticleOk(stdPart, base, rest, e.particles, e.as, e.bs, !(e.dir & 4))) continue;
                    std::wstring_view br(e.br);
                    if (nextClause.size() >= br.size() && std::wstring_view(nextClause).substr(0, br.size()) == br) {
                        out.assign(e.as);
                        out.append(rest);
                        if (lightPartner) *lightPartner = IsUniversalPredicate(e.bs);
                        return true;
                    }
                }
            }
            if (!gCollocationOptions.lemma) continue;
            auto lt = _lemByAr.find(key);
            if (lt == _lemByAr.end()) continue;
            for (uint32_t idx : lt->second) {
                const AddyCollocLemma& e = kAddyCollocLemmas[idx];
                if (!(e.dir & 1) || !LemmaFirstParticleOk(e, stdPart, base, rest, nextClause)) continue;
                if (LemmaStarts(e, nextClause)) {
                    out.assign(e.as);
                    out.append(rest);
                    if (lightPartner) *lightPartner = IsUniversalLemma(e);
                    return true;
                }
            }
        }
        return false;
    }

    // v1.2.8 (honorPrefix): DecideFirst for a clause that starts with the beautifying ご / お, which the rows do not
    // write (ご訃報に|接し). The caller checks that the current rendering has the prefix in Kana (ご不法に), so that
    // the ご of 語学力 is not taken for one. Only a Kanji word after the prefix.
    bool DecideFirstHonor(const std::wstring& reading, const std::wstring& nextClause, std::wstring& out,
                          bool* lightPartner = nullptr, bool* otherSpelling = nullptr) const {
        if (!gCollocationOptions.honorPrefix || reading.size() < 4 || (reading[0] != L'ご' && reading[0] != L'お') ||
            reading[1] == L'ご' || reading[1] == L'お') return false;
        std::wstring w;
        if (!DecideFirst(reading.substr(1), nextClause, w, lightPartner, otherSpelling) || w.empty() || !IsKanji(w[0])) return false;
        out = reading.substr(0, 1) + w;
        return true;
    }

    // v1.2.8 (homo128 bit 64): A and B of one row inside ONE clause with no particle between them (きゅうかん|たいおうは
    // = 急患 + 対応, かみ|きったんだ = 髪 + 切った, しめい|らんには = 氏名 + 欄). Only rows that name "no particle" ('-')
    // themselves: a row for を / が, which v1.2.3 also lets hold without the particle, would read the inside of one word
    // (おと|した = 音がした in 落とした, した|まわった = 舌が回る in 下回った, はなし|あう = 話が合う in 話し合う).
    // The rendering must already spell one of the two words as the row does, followed by the rest of the reading in
    // Kana, so that only the other word changes, to a spelling with other Kanji (話し -> 話 or 缶詰 -> 缶詰め is only
    // okurigana); every matching row must agree, and a row naming the current spelling keeps it.
    bool DecideInner(const std::wstring& reading, const std::wstring& rendering, std::wstring& out) const {
        if (reading.size() < 3) return false;
        std::wstring found;
        bool conflict = false, keep = false;
        auto otherKanji = [](std::wstring_view now, std::wstring_view row) {
            std::wstring a, b;
            for (wchar_t c : now) if (IsKanji(c) || IsKatakana(c)) a.push_back(c);
            for (wchar_t c : row) if (IsKanji(c) || IsKatakana(c)) b.push_back(c);
            return !a.empty() && !b.empty() && a != b;
        };
        auto consider = [&](const wchar_t* as, const wchar_t* bs, std::wstring_view restR, unsigned dir) {
            const std::wstring want = std::wstring(as) + bs + std::wstring(restR);
            if (want == rendering) { keep = true; return; }
            const std::wstring tailB = std::wstring(bs) + std::wstring(restR);
            const std::wstring_view r(rendering);
            bool ok = false;
            // B as the row writes it, A otherwise (the first word is decided)
            if ((dir & 1) && r.size() > tailB.size() && r.substr(r.size() - tailB.size()) == tailB)
                ok = otherKanji(r.substr(0, r.size() - tailB.size()), as);
            // A as the row writes it, B otherwise (the second word is decided)
            const size_t asLen = std::wstring_view(as).size();
            if (!ok && (dir & 2) && r.size() > asLen + restR.size() && r.substr(0, asLen) == as &&
                r.substr(r.size() - restR.size()) == restR)
                ok = otherKanji(r.substr(asLen, r.size() - asLen - restR.size()), bs);
            if (!ok) return;
            if (!found.empty() && found != want) conflict = true;
            found = want;
        };
        auto noParticle = [](const wchar_t* particles) { return particles[0] && ParticleAllowed(particles, L"", false); };
        const size_t maxLen = reading.size() - 1 < _maxAr ? reading.size() - 1 : _maxAr;
        for (size_t len = maxLen; len >= 2; --len) {
            const std::wstring_view key = std::wstring_view(reading).substr(0, len), r2 = std::wstring_view(reading).substr(len);
            auto it = _byAr.find(key);
            if (it != _byAr.end()) {
                for (uint32_t idx : it->second) {
                    const AddyCollocation& e = kAddyCollocations[idx];
                    const std::wstring_view br(e.br);
                    if (r2.size() < br.size() || r2.substr(0, br.size()) != br) continue;
                    if (!noParticle(e.particles)) continue;
                    const std::wstring_view restR = r2.substr(br.size());
                    if (!IsKanaTail(restR)) continue;
                    consider(e.as, e.bs, restR, e.dir);
                }
            }
            auto lt = _lemByAr.find(key);
            if (gCollocationOptions.lemma && lt != _lemByAr.end()) {
                for (uint32_t idx : lt->second) {
                    const AddyCollocLemma& e = kAddyCollocLemmas[idx];
                    const std::wstring_view sr(e.sr);
                    if (r2.size() <= sr.size() || r2.substr(0, sr.size()) != sr) continue;
                    if (!noParticle(e.particles) || !LemmaStarts(e, r2) || LooksLikeAru(e, r2.substr(sr.size()))) continue;
                    consider(e.as, e.ss, r2.substr(sr.size()), e.dir);
                }
            }
        }
        if (conflict || keep || found.empty()) return false;
        out = found;
        return true;
    }

    // The converted text so far ends with spelling A + particle (+ at most `kMaxGap` more characters) and the clause
    // `reading` starts with B: returns spelling B + the rest of the reading.
    // `lemmaRest` (optional) = for a lemma row, the length of the conjugational ending after the stem (0 = prefix row):
    // the caller can then re-base a current rendering whose stem is spelled otherwise (抑えて -> 押さえて, 取り直す -> 撮り直す).
    // `lemmaOnly` = skip the prefix rows (the caller's second try when a prefix row did not fit the word form).
    bool DecideSecond(const std::wstring& prevContext, const std::wstring& reading, std::wstring& out,
                      size_t* lemmaRest = nullptr, bool lemmaOnly = false, const std::wstring* prevReading = nullptr,
                      size_t* prefixLen = nullptr) const {
        if (lemmaRest) *lemmaRest = 0;
        if (prefixLen) *prefixLen = 0;
        // v1.2.7: `prevReading` (optional) = the reading of the text before; a row whose first word is read otherwise
        // there is another word with the same spelling (敵 = かたき + 討つ is not 敵 = てき + 撃つ).
        auto readOk = [&](const wchar_t* ar) { return !prevReading || prevReading->empty() || prevReading->find(ar) != std::wstring::npos; };
        if (prevContext.empty() || reading.size() < 2) return false;
        const size_t maxLen = reading.size() < _maxBr ? reading.size() : _maxBr;
        for (size_t len = lemmaOnly ? 1 : maxLen; len >= 2; --len) {
            auto it = _byBr.find(std::wstring_view(reading).substr(0, len));
            if (it == _byBr.end()) continue;
            for (uint32_t idx : it->second) {
                const AddyCollocation& e = kAddyCollocations[idx];
                if (!(e.dir & 2) || !readOk(e.ar)) continue;
                if (!FollowsFirstWord(e.as, e.particles, e.br, prevContext, !(e.dir & 4), e.bs)) continue;
                // v1.2.8 (longestMatch): a lemma row whose stem is longer than this prefix names the word more exactly
                // (壁紙を|はりかえたい: はりかえ 張り替え, not はり 貼り).
                if (gCollocationOptions.longestMatch && DecideSecondLemma(prevContext, reading, out, lemmaRest, prevReading, len + 1))
                    return true;
                if (gCollocationOptions.nounRestOk && len < reading.size() &&
                    !gCollocationOptions.nounRestOk(gCollocationOptions.nounRestCtx, e.br, e.bs, std::wstring_view(reading).substr(len)))
                    continue;
                out.assign(e.bs);
                out.append(reading, len, std::wstring::npos);
                if (prefixLen) *prefixLen = len;
                return true;
            }
        }
        return DecideSecondLemma(prevContext, reading, out, lemmaRest, prevReading, 1);
    }

    // The lemma rows of DecideSecond, for stems of at least `minStem` characters.
    bool DecideSecondLemma(const std::wstring& prevContext, const std::wstring& reading, std::wstring& out,
                           size_t* lemmaRest, const std::wstring* prevReading, size_t minStem) const {
        auto readOk = [&](const wchar_t* ar) { return !prevReading || prevReading->empty() || prevReading->find(ar) != std::wstring::npos; };
        if (!gCollocationOptions.lemma || IsAdverbLookalike(reading)) return false;
        const size_t maxStem = reading.size() - 1 < _maxStem ? reading.size() - 1 : _maxStem;
        for (size_t len = maxStem; len >= 1 && len >= minStem; --len) {
            auto it = _lemByStem.find(std::wstring_view(reading).substr(0, len));
            if (it == _lemByStem.end()) continue;
            const std::wstring_view rest = std::wstring_view(reading).substr(len);
            for (uint32_t idx : it->second) {
                const AddyCollocLemma& e = kAddyCollocLemmas[idx];
                if (!(e.dir & 2) || !ConjOk(e.klass, rest, len) || !readOk(e.ar)) continue;
                // (v1.2.8 G4 howto128 bit 8: a row in Kana takes no potential form: 時間が|かかれている is 書かれている)
                if (gCollocationOptions.kanaNoPotential && KanaStem(e) && IsGodanPotential(e.klass, rest)) continue;
                if (!FollowsFirstWord(e.as, e.particles, reading.c_str(), prevContext) &&
                    // (v1.2.8 G4 howto128 bit 1: 天ぷらの|あげかた = 天ぷらを揚げる)
                    !(gCollocationOptions.howtoNo && HowtoRest(e.klass, rest) && prevContext.back() == L'の' &&
                      FollowsFirstWord(e.as, e.particles, reading.c_str(), prevContext.substr(0, prevContext.size() - 1) + L"を"))) continue;
                // あった / あって is ある far more often than 会う / 合う / 遭う (時間がいくらあっても足りない):
                // only に / と / で name a partner of 会う / 合う (友達に会った, 駅で会って).
                if (LooksLikeAru(e, rest) && !FollowsFirstWord(e.as, L"に/と/で", reading.c_str(), prevContext)) continue;
                if (prevContext.back() == L'を' && IsGodanPotential(e.klass, rest)) continue;
                out.assign(e.ss);
                out.append(rest);
                if (lemmaRest) *lemmaRest = rest.size();
                return true;
            }
        }
        return false;
    }

    // v1.2.3 modifier form: the clause `reading` is a noun-modifying form of the verb / adjective B (泊まった, 弾く,
    // 飼っている, 暑い) and the next clause is the noun A (+ particle): returns spelling B + the rest.
    // Only when every matching row agrees on the spelling.
    bool DecideByModifiedNoun(const std::wstring& reading, const std::wstring& nextClause, std::wstring& out,
                              size_t* lemmaRest = nullptr) const {
        if (lemmaRest) *lemmaRest = 0;
        if (!gCollocationOptions.lemma || !gCollocationOptions.modifier) return false;
        if (reading.size() < 2 || nextClause.empty() || !EndsAttributive(reading) || IsAdverbLookalike(reading)) return false;
        const size_t maxStem = reading.size() - 1 < _maxStem ? reading.size() - 1 : _maxStem;
        const AddyCollocLemma* found = nullptr;
        size_t foundLen = 0;
        for (size_t len = maxStem; len >= 1; --len) {
            auto it = _lemByStem.find(std::wstring_view(reading).substr(0, len));
            if (it == _lemByStem.end()) continue;
            const std::wstring_view rest = std::wstring_view(reading).substr(len);
            for (uint32_t idx : it->second) {
                const AddyCollocLemma& e = kAddyCollocLemmas[idx];
                if (!(e.dir & 2) || !AttributiveOk(e.klass, rest) || LooksLikeAru(e, rest)) continue;
                if (gCollocationOptions.kanaNoPotential && KanaStem(e) && IsGodanPotential(e.klass, rest)) continue;
                std::wstring_view ar(e.ar);
                if (ar.size() < 2 && !HasStar(e.particles)) continue; // は, ひ, き ... : too short to trust without a particle
                // 行った|あと, 立った|とき: a formal noun says nothing about the verb before it (後で言う, 時が経つ).
                if (IsFormalNoun(ar) || !ObjectLike(e.particles)) continue;
                if (nextClause.size() < ar.size() || std::wstring_view(nextClause).substr(0, ar.size()) != ar) continue;
                std::wstring_view base;
                if (!SplitParticle(std::wstring_view(nextClause).substr(ar.size()), base)) continue;
                if (found && std::wstring_view(found->ss) != std::wstring_view(e.ss)) return false;
                if (!found) { found = &e; foundLen = len; }
            }
        }
        if (!found) return false;
        out.assign(found->ss);
        out.append(reading, foundLen, std::wstring::npos);
        if (lemmaRest) *lemmaRest = reading.size() - foundLen;
        return true;
    }

    // Topic forms: the partner word is not next to this clause but somewhere else in the same sentence
    // (サッカーの代表戦を友達の家で|かんせんした -> 観戦した, 図書館は改修工事のため来月まで|きゅうかんします -> 休館します).
    // Only a specific partner counts (two or more Kanji / Katakana, no Hiragana), and only when every matching
    // entry agrees on the spelling.

    // `sentenceSoFar` = the text of the clauses before this one. Returns spelling B + the rest of the reading.
    bool DecideSecondTopic(const std::wstring& sentenceSoFar, const std::wstring& reading, std::wstring& out) const {
        if (_count == 0 || sentenceSoFar.size() < 2 || reading.size() < 2) return false;
        const size_t maxLen = reading.size() < _maxBr ? reading.size() : _maxBr;
        for (size_t len = maxLen; len >= 2; --len) {
            auto it = _byBr.find(std::wstring_view(reading).substr(0, len));
            if (it == _byBr.end()) continue;
            const wchar_t* found = nullptr;
            bool conflict = false;
            for (uint32_t idx : it->second) {
                const AddyCollocation& e = kAddyCollocations[idx];
                // (+8: a v1.2.3 row has sentence scope only where it says '*': 交通 + 遺児 is the compound 交通遺児 only)
                if (!(e.dir & 2) || (e.dir & 8) || !IsSpecific(e.as) || !IsSpecific(e.bs)) continue;
                if (sentenceSoFar.find(e.as) == std::wstring::npos) continue;
                if (found && std::wstring_view(found) != std::wstring_view(e.bs)) { conflict = true; break; }
                found = e.bs;
            }
            if (conflict) return false;
            if (found) {
                out.assign(found);
                out.append(reading, len, std::wstring::npos);
                return true;
            }
        }
        return false;
    }

    // The clause `reading` is "A + particle" and one of the later clauses starts with B: returns spelling A + particle.
    bool DecideFirstTopic(const std::wstring& reading, const std::vector<std::wstring>& clauses, size_t firstLater,
                          std::wstring& out) const {
        if (_count == 0 || reading.empty() || firstLater >= clauses.size()) return false;
        const size_t maxLen = reading.size() < _maxAr ? reading.size() : _maxAr;
        for (size_t len = maxLen; len >= 2; --len) {
            std::wstring_view rest = std::wstring_view(reading).substr(len);
            std::wstring_view base;
            if (!SplitParticle(rest, base)) continue;
            auto it = _byAr.find(std::wstring_view(reading).substr(0, len));
            if (it == _byAr.end()) continue;
            const wchar_t* found = nullptr;
            bool conflict = false;
            for (uint32_t idx : it->second) {
                const AddyCollocation& e = kAddyCollocations[idx];
                if (!(e.dir & 1) || (e.dir & 8) || !IsSpecific(e.as) || !IsSpecific(e.bs)) continue;
                std::wstring_view br(e.br);
                if (br.size() < 3) continue;
                bool hit = false;
                for (size_t k = firstLater; k < clauses.size() && !hit; ++k) {
                    hit = clauses[k].size() >= br.size() && std::wstring_view(clauses[k]).substr(0, br.size()) == br;
                }
                if (!hit) continue;
                if (found && std::wstring_view(found) != std::wstring_view(e.as)) { conflict = true; break; }
                found = e.as;
            }
            if (conflict) return false;
            if (found) {
                out.assign(found);
                out.append(rest);
                return true;
            }
        }
        return false;
    }

    // v1.2.3 sentence scope ('*' rows). `clauses` = the readings of every clause of the sentence, `surfaces` = how the
    // whole-sentence conversion rendered each of them ("" = unknown), `self` = the index of the clause being decided.
    // The partner counts when another clause's rendering contains spelling A, or another clause reads A + particle.
    // Returns spelling B + the rest of the reading; false when no row matches or two rows disagree.
    bool DecideSecondStar(const std::vector<std::wstring>& clauses, const std::vector<std::wstring>& surfaces,
                          size_t self, std::wstring& out, size_t* lemmaRest = nullptr) const {
        if (lemmaRest) *lemmaRest = 0;
        if (!gCollocationOptions.star || self >= clauses.size() || clauses.size() < 2) return false;
        const std::wstring& reading = clauses[self];
        if (reading.size() < 2) return false;
        std::wstring_view foundS;
        size_t foundLen = 0;
        bool conflict = false, foundLemma = false;
        const std::wstring others = OtherClauses(clauses, surfaces, self);
        auto partnerHere = [&](const wchar_t* ar, const wchar_t* as) {
            return WordInSentence(clauses, surfaces, self, others, ar, as);
        };
        auto take = [&](std::wstring_view bs, size_t len) {
            if (!foundS.empty() && foundS != bs) { conflict = true; return; }
            if (foundS.empty()) { foundS = bs; foundLen = len; }
        };
        const size_t maxLen = reading.size() < _maxBr ? reading.size() : _maxBr;
        for (size_t len = maxLen; len >= 2 && foundS.empty() && !conflict; --len) {
            auto it = _byBr.find(std::wstring_view(reading).substr(0, len));
            if (it == _byBr.end()) continue;
            for (uint32_t idx : it->second) {
                const AddyCollocation& e = kAddyCollocations[idx];
                if (!(e.dir & 2) || !HasStar(e.particles) || !partnerHere(e.ar, e.as)) continue;
                take(e.bs, len);
            }
        }
        if (foundS.empty() && !conflict && gCollocationOptions.lemma && !IsAdverbLookalike(reading)) {
            const size_t maxStem = reading.size() - 1 < _maxStem ? reading.size() - 1 : _maxStem;
            for (size_t len = maxStem; len >= 1 && foundS.empty() && !conflict; --len) {
                auto it = _lemByStem.find(std::wstring_view(reading).substr(0, len));
                if (it == _lemByStem.end()) continue;
                const std::wstring_view rest = std::wstring_view(reading).substr(len);
                for (uint32_t idx : it->second) {
                    const AddyCollocLemma& e = kAddyCollocLemmas[idx];
                    if (!(e.dir & 2) || !HasStar(e.particles) || !ConjOk(e.klass, rest, len)) continue;
                    if (LooksLikeAru(e, rest) || !partnerHere(e.ar, e.as)) continue;
                    take(e.ss, len);
                    foundLemma = true;
                }
            }
        }
        if (conflict || foundS.empty()) return false;
        out.assign(foundS);
        out.append(reading, foundLen, std::wstring::npos);
        if (lemmaRest && foundLemma) *lemmaRest = reading.size() - foundLen;
        return true;
    }

    // The clause clauses[self] reads "A + particle" and another clause of the sentence starts with B ('*' rows):
    // returns spelling A + particle.
    bool DecideFirstStar(const std::vector<std::wstring>& clauses, const std::vector<std::wstring>& surfaces,
                         size_t self, std::wstring& out) const {
        if (!gCollocationOptions.star || self >= clauses.size() || clauses.size() < 2) return false;
        const std::wstring& reading = clauses[self];
        const std::wstring others = OtherClauses(clauses, surfaces, self);
        const size_t maxAr = _maxAr > _maxLemAr ? _maxAr : _maxLemAr;
        const size_t maxLen = reading.size() < maxAr ? reading.size() : maxAr;
        for (size_t len = maxLen; len >= 2; --len) {
            std::wstring_view rest = std::wstring_view(reading).substr(len);
            std::wstring_view base;
            // (v1.2.8 starSuru: or a Kanji noun + する, せんたく|したら … ちぢんだ = 洗濯 + 縮む)
            const bool suru = !SplitParticle(rest, base) && gCollocationOptions.starSuru && IsSuruForm(rest);
            if (!suru && !SplitParticle(rest, base)) continue;
            const std::wstring_view key = std::wstring_view(reading).substr(0, len);
            std::wstring_view found;
            bool conflict = false;
            auto it = _byAr.find(key);
            if (it != _byAr.end()) {
                for (uint32_t idx : it->second) {
                    const AddyCollocation& e = kAddyCollocations[idx];
                    if (!(e.dir & 1) || !HasStar(e.particles) || (suru && !AllKanji(e.as))) continue;
                    if (!WordInSentence(clauses, surfaces, self, others, e.br, e.bs)) continue;
                    if (!found.empty() && found != std::wstring_view(e.as)) { conflict = true; break; }
                    found = e.as;
                }
            }
            auto lt = _lemByAr.find(key);
            if (!conflict && gCollocationOptions.lemma && lt != _lemByAr.end()) {
                for (uint32_t idx : lt->second) {
                    const AddyCollocLemma& e = kAddyCollocLemmas[idx];
                    if (!(e.dir & 1) || !HasStar(e.particles) || (suru && !AllKanji(e.as))) continue;
                    bool hit = false;
                    for (size_t k = 0; k < clauses.size() && !hit; ++k) {
                        if (k == self || !LemmaStarts(e, clauses[k])) continue;
                        // The whole-sentence conversion must have written that clause as this word, or left it in
                        // Hiragana: はるやすみは = 春休みは is not a form of 貼る (切手 + 貼る).
                        if (k < surfaces.size() && !surfaces[k].empty()) {
                            const std::wstring_view sf(surfaces[k]), ss(e.ss), sr(e.sr);
                            if (sf.substr(0, ss.size()) != ss && sf.substr(0, sr.size()) != sr &&
                                !(gCollocationOptions.starSuru && SameFormOtherKanji(sf, e, clauses[k]))) continue;
                        }
                        hit = true;
                    }
                    if (!hit) continue;
                    if (!found.empty() && found != std::wstring_view(e.as)) { conflict = true; break; }
                    found = e.as;
                }
            }
            if (conflict) return false;
            if (!found.empty()) {
                out.assign(found);
                out.append(rest);
                return true;
            }
        }
        return false;
    }

    // Is `rest` (what follows the stem in the reading) a conjugated ending of a word of class `klass`?
    // Deliberately strict: every accepted ending is a real form (とら+ない, とり+ます, とる, とれ+ば, とろ+う, とっ+た),
    // so that とりあえず, とりひき or あつかう are not taken for forms of 撮る / 暑い.
    static bool ConjOk(wchar_t klass, std::wstring_view rest, size_t stemLen) {
        if (rest.empty()) return false;
        static constexpr std::wstring_view kAfterI[] = { // what may follow a 連用形
            L"ます", L"まし", L"ませ", L"たい", L"たく", L"たか", L"たが", L"なが", L"なさ", L"なお", L"に", L"すぎ", L"そう",
            L"やす", L"はじ", L"おわ", L"おえ", L"つづ", L"かた", L"きる", L"きれ", L"きっ", L"わす", L"、"};
        auto startsAny = [](std::wstring_view s, const std::wstring_view* list, size_t n) {
            for (size_t i = 0; i < n; ++i) if (s.size() >= list[i].size() && s.substr(0, list[i].size()) == list[i]) return true;
            return false;
        };
        const wchar_t c = rest[0];
        const wchar_t next = rest.size() >= 2 ? rest[1] : 0;
        auto in = [](std::wstring_view set, wchar_t ch) { return ch && set.find(ch) != std::wstring_view::npos; };
        // What may follow the dictionary form inside one clause: nothing, a particle / auxiliary, or a formal noun.
        // (むく|む is むくむ, かく|す is 隠す, よう|やく is ようやく, なる|べく is なるべく, みる|く is ミルク.)
        auto afterDict = [&](std::wstring_view tail) {
            if (tail.empty() || tail == L"は") return true;
            if (in(L"とのんかよねながしだでもにをさぞぜわけ、", tail[0])) return true;
            static constexpr std::wstring_view kAfterDict[] = {
                L"まで", L"まえ", L"まま", L"らし", L"べき", L"そう", L"こと", L"ころ", L"はず", L"ほど", L"ほう", L"ほか",
                L"つもり", L"ついで", L"ため", L"たび", L"みたい", L"って", L"っぽ", L"じかん", L"じゃ", L"ひと",
                L"ひつよう", L"ばあい", L"ばかり", L"くらい", L"ぐらい", L"くせ"};
            return startsAny(tail, kAfterDict, sizeof(kAfterDict) / sizeof(kAfterDict[0]));
        };
        if (klass == L'i') {
            static constexpr std::wstring_view kAdj[] = {L"い", L"く", L"かっ", L"かろ", L"けれ", L"さ", L"すぎ", L"そう"};
            return startsAny(rest, kAdj, sizeof(kAdj) / sizeof(kAdj[0]));
        }
        if (klass == L'1') {
            if (c == L'る') return afterDict(rest.substr(1));
            if (stemLen >= 2) {
                if (in(L"たてなまよれらさずちと", c)) return true;
                return startsAny(rest, kAfterI, sizeof(kAfterI) / sizeof(kAfterI[0]));
            }
            static constexpr std::wstring_view kShort[] = { // one-kana stems (みる, きる, ねる, でる): whole endings only
                L"た", L"て", L"ない", L"なか", L"なが", L"なさ", L"なく", L"なけ", L"ます", L"まし", L"ませ", L"よう",
                L"れば", L"られ", L"させ", L"ちゃ", L"とく", L"とい", L"とけ", L"すぎ", L"そう", L"やす", L"はじ", L"おわ",
                L"つづ", L"かた", L"にい", L"にく", L"にき", L"にこ"};
            return startsAny(rest, kShort, sizeof(kShort) / sizeof(kShort[0]));
        }
        const wchar_t* row = nullptr; // a i u e o + the kana before た / て
        switch (klass) {
        case L'k': row = L"かきくけこい"; break;
        case L'K': row = L"かきくけこっ"; break;
        case L'g': row = L"がぎぐげごい"; break;
        case L's': row = L"さしすせそし"; break;
        case L't': row = L"たちつてとっ"; break;
        case L'n': row = L"なにぬねのん"; break;
        case L'b': row = L"ばびぶべぼん"; break;
        case L'm': row = L"まみむめもん"; break;
        case L'r': row = L"らりるれろっ"; break;
        case L'w': row = L"わいうえおっ"; break;
        default: return false;
        }
        const bool voiced = klass == L'g' || klass == L'n' || klass == L'b' || klass == L'm';
        if (c == row[5]) {
            // (v1.2.4: かいたい is 買いたい, never 書いた + い)
            if (klass == L'k' && next == L'た' && rest.size() >= 3 && rest[2] == L'い') return false;
            if (in(voiced ? L"だでじ" : L"たてち", next)) return true;
            // 〜とく / 〜といて / 〜とけ / 〜とこう (撮っとく), but not the adverbs きっと, もっと, やっと
            if (next == (voiced ? L'ど' : L'と') && rest.size() >= 3 && in(L"くいけこ", rest[2])) return true;
        }
        if (c == row[0]) return in(L"なれせずんさ", next);
        if (c == row[1]) return rest.size() == 1 || startsAny(rest.substr(1), kAfterI, sizeof(kAfterI) / sizeof(kAfterI[0]));
        if (c == row[2]) return afterDict(rest.substr(1));
        if (c == row[3]) return in(L"ばるたてなまず", next);
        if (c == row[4]) return next == L'う';
        return false;
    }

    // かける / とれた / かえない as the potential form of a five-row verb (描ける, 撮れた, 買えない). After を the reading is
    // rather a verb of its own (絵を掛ける, 席を替える), so the caller does not take the lemma row there.
    static bool IsGodanPotential(wchar_t klass, std::wstring_view rest) {
        if (rest.size() < 2) return false;
        std::wstring_view e;
        switch (klass) {
        case L'k': case L'K': e = L"け"; break;
        case L'g': e = L"げ"; break;
        case L's': e = L"せ"; break;
        case L't': e = L"て"; break;
        case L'n': e = L"ね"; break;
        case L'b': e = L"べ"; break;
        case L'm': e = L"め"; break;
        case L'r': e = L"れ"; break;
        case L'w': e = L"え"; break;
        default: return false;
        }
        return rest[0] == e[0] && std::wstring_view(L"るたてなまず").find(rest[1]) != std::wstring_view::npos;
    }

    // v1.2.8 G4: `rest` (the reading after a lemma row's stem) is the 連用形 + かた: 揚げ|かた, 干|しかた, 行|きかた.
    static bool HowtoRest(wchar_t klass, std::wstring_view rest) {
        if (klass == L'1') return HowtoClause(rest);
        const wchar_t* row = GodanRow(klass);
        return row && rest.size() >= 3 && rest[0] == row[1] && HowtoClause(rest.substr(1));
    }

    // v1.2.8 G4: `c` is かた + nothing or a particle (かた, かたが, かたを, かたには): not かたち, かたい, かたづけ.
    static bool HowtoClause(std::wstring_view c) {
        if (c.size() < 2 || c.substr(0, 2) != L"かた") return false;
        std::wstring_view t = c.substr(2), base;
        return t.empty() || SplitParticle(t, base) || t == L"って" || t == L"だけ" || t == L"なら" || t == L"とか";
    }

    static const wchar_t* GodanRow(wchar_t klass) {
        switch (klass) {
        case L'k': return L"かきくけこい";
        case L'K': return L"かきくけこっ";
        case L'g': return L"がぎぐげごい";
        case L's': return L"さしすせそし";
        case L't': return L"たちつてとっ";
        case L'n': return L"なにぬねのん";
        case L'b': return L"ばびぶべぼん";
        case L'm': return L"まみむめもん";
        case L'r': return L"らりるれろっ";
        case L'w': return L"わいうえおっ";
        default: return nullptr;
        }
    }

    // v1.2.8 G4: the row writes its verb / adjective in Kana (a Kana row of the v1.2.8 build: 時間 + かかる).
    static bool KanaStem(const AddyCollocLemma& e) { return std::wstring_view(e.sr) == std::wstring_view(e.ss); }

    // DecideFirst for a lemma row: the particle fits, or (v1.2.8 G4 howto128 bit 1) it is の and the next clause is
    // the 連用形 + かた of the row's verb (天ぷらの|あげかた, with a row for 天ぷら を 揚げる).
    static bool LemmaFirstParticleOk(const AddyCollocLemma& e, bool stdPart, std::wstring_view base, std::wstring_view rest,
                                     const std::wstring& nextClause) {
        if (FirstParticleOk(stdPart, base, rest, e.particles, e.as, nullptr, true)) return true;
        if (!gCollocationOptions.howtoNo || !stdPart || rest != L"の") return false;
        std::wstring_view sr(e.sr), nc(nextClause);
        if (nc.size() <= sr.size() || nc.substr(0, sr.size()) != sr || !HowtoRest(e.klass, nc.substr(sr.size()))) return false;
        return ParticleAllowed(e.particles, L"を", true);
    }

    // v1.2.10 (seg1210 bit 64): the rows whose first word has the reading `ar` (indexes into kAddyCollocations /
    // kAddyCollocLemmas), for the lattice (Seg1210.h). nullptr = none.
    const std::vector<uint32_t>* PrefixRowsOf(std::wstring_view ar) const {
        auto it = ar.size() > _maxAr ? _byAr.end() : _byAr.find(ar);
        return it == _byAr.end() ? nullptr : &it->second;
    }
    const std::vector<uint32_t>* LemmaRowsOf(std::wstring_view ar) const {
        auto it = ar.size() > _maxLemAr ? _lemByAr.end() : _lemByAr.find(ar);
        return it == _lemByAr.end() ? nullptr : &it->second;
    }

private:
    static constexpr size_t kMaxGap = 4; // たくさん / いっぱい / すこし between the particle and the second word

    static bool IsUniversalPredicate(const wchar_t* bs) {
        static constexpr std::wstring_view kStems[] = {
            L"ある", L"あり", L"あっ", L"あれ", L"あろ", L"ない", L"なか", L"なく", L"なけ", L"なる", L"なり", L"なっ",
            L"なら", L"なれ", L"なろ", L"する", L"して", L"した", L"しま", L"しな", L"いる", L"いて", L"いた", L"いま",
            L"いな", L"でき"};
        std::wstring_view s(bs);
        for (auto st : kStems) if (s.size() >= st.size() && s.substr(0, st.size()) == st) return true;
        return false;
    }

    // Two or more characters, all Kanji / Katakana: 図書館, サッカー, 試合 (not 人, not 行く, not もら).
    static bool IsSpecific(const wchar_t* w) {
        size_t n = 0;
        for (; w[n]; ++n) {
            wchar_t c = w[n];
            if (!(IsKanji(c) || (c >= 0x30A1 && c <= 0x30FC))) return false;
        }
        return n >= 2;
    }

    // Readings that look like a verb form but are an adverb: この写真|とってもきれい is not 撮っても.
    static bool IsAdverbLookalike(std::wstring_view reading) {
        // ... or a particle: 配置に|ついて質問する is について, not 就いて (the row 配置 + 就く covers 配置に就く / 就いた).
        // (v1.2.4: させ… is the causative of する, not a form of 指す / 刺す: 場所を確認|させてください)
        // v1.2.9 (colx129 bit 1): とっても + もらう is the て-form + もらう, not the adverb (写真館で|とってもらった).
        if (gCollocationOptions.teMorau && reading.size() >= 6 && reading.substr(0, 5) == L"とってもら") {
            static constexpr std::wstring_view kMorau[] = {L"う", L"った", L"って", L"っちゃ", L"い", L"え", L"わ", L"お"};
            for (auto m : kMorau) if (reading.size() >= 5 + m.size() && reading.substr(5, m.size()) == m) return false;
        }
        static constexpr std::wstring_view kWords[] = {L"とっても", L"ついて", L"させ"};
        for (auto w : kWords) if (reading.size() >= w.size() && reading.substr(0, w.size()) == w) return true;
        // 〜に|よって (店によって違う) is the particle far more often than 寄って / 酔って / 依って.
        return reading == L"よって" || reading == L"よっては" || reading == L"よっても";
    }

    // The clause can stand directly before a noun: 泊まった, 弾く, 飼っている, 暑い, 買わない.
    static bool EndsAttributive(std::wstring_view reading) {
        static constexpr std::wstring_view kEnd = L"るただうくぐすつぬぶむい";
        return kEnd.find(reading.back()) != std::wstring_view::npos;
    }

    // `rest` is a whole noun-modifying ending (not just the start of one): 泊ま|った, 弾|く, 飼|っている, 買|わない,
    // 着|ていく. Stricter than ConjOk because nothing but the noun follows (たたんだ is not 絶たん + だ).
    static bool AttributiveOk(wchar_t klass, std::wstring_view rest) {
        if (rest.empty()) return false;
        auto isOne = [](std::wstring_view s, const std::wstring_view* list, size_t n) {
            for (size_t i = 0; i < n; ++i) if (s == list[i]) return true;
            return false;
        };
        static constexpr std::wstring_view kAdj[] = {L"い", L"かった", L"くない", L"くなかった"};
        static constexpr std::wstring_view kIchidan[] = {
            L"る", L"た", L"ない", L"なかった", L"ている", L"ていた", L"てる", L"てた", L"たい", L"られる", L"られた",
            L"ていく", L"ていった", L"てくる", L"てきた", L"ておく", L"ておいた"};
        static constexpr std::wstring_view kAfterTa[] = {
            L"た", L"ている", L"ていた", L"てる", L"てた", L"ていく", L"ていった", L"てくる", L"てきた", L"ておく", L"ておいた"};
        static constexpr std::wstring_view kAfterDa[] = {
            L"だ", L"でいる", L"でいた", L"でる", L"でた", L"でいく", L"でいった", L"でくる", L"できた", L"でおく", L"でおいた"};
        static constexpr std::wstring_view kAfterA[] = {L"ない", L"なかった", L"れる", L"れた", L"せる", L"せた"};
        static constexpr std::wstring_view kAfterE[] = {L"る", L"た", L"ない", L"ている", L"てる"};
        if (klass == L'i') return isOne(rest, kAdj, sizeof(kAdj) / sizeof(kAdj[0]));
        if (klass == L'1') return isOne(rest, kIchidan, sizeof(kIchidan) / sizeof(kIchidan[0]));
        const wchar_t* row = nullptr;
        switch (klass) {
        case L'k': row = L"かきくけこい"; break;
        case L'K': row = L"かきくけこっ"; break;
        case L'g': row = L"がぎぐげごい"; break;
        case L's': row = L"さしすせそし"; break;
        case L't': row = L"たちつてとっ"; break;
        case L'n': row = L"なにぬねのん"; break;
        case L'b': row = L"ばびぶべぼん"; break;
        case L'm': row = L"まみむめもん"; break;
        case L'r': row = L"らりるれろっ"; break;
        case L'w': row = L"わいうえおっ"; break;
        default: return false;
        }
        const bool voiced = klass == L'g' || klass == L'n' || klass == L'b' || klass == L'm';
        const wchar_t c = rest[0];
        const std::wstring_view tail = rest.substr(1);
        if (c == row[2]) return tail.empty();
        if (c == row[5] && (voiced ? isOne(tail, kAfterDa, sizeof(kAfterDa) / sizeof(kAfterDa[0]))
                                   : isOne(tail, kAfterTa, sizeof(kAfterTa) / sizeof(kAfterTa[0])))) return true;
        if (c == row[0]) return isOne(tail, kAfterA, sizeof(kAfterA) / sizeof(kAfterA[0]));
        if (c == row[1]) return tail == L"たい";
        if (c == row[3]) return isOne(tail, kAfterE, sizeof(kAfterE) / sizeof(kAfterE[0]));
        return false;
    }

    // あと, とき, こと ...: nouns that any clause can modify.
    static bool IsFormalNoun(std::wstring_view ar) {
        static constexpr std::wstring_view kNouns[] = {
            L"あと", L"とき", L"こと", L"もの", L"ところ", L"ため", L"ほう", L"はず", L"わけ", L"つもり", L"まえ", L"うち",
            L"あいだ", L"ころ", L"ひと", L"ひ", L"ばしょ", L"じかん", L"とおり", L"まま", L"ばあい", L"かた", L"やつ",
            L"ひとたち", L"かんじ", L"き", L"よう", L"けっか", L"りゆう", L"いみ", L"はなし", L"ほか", L"つぎ", L"さい",
            L"じき", L"ご", L"じてん", L"だんかい", L"とちゅう", L"さいご", L"さいしょ", L"ばん", L"あさ", L"よる"};
        for (auto w : kNouns) if (ar == w) return true;
        return false;
    }

    // The row's particles allow を / が / に (the noun is what the verb acts on: 曲を弾く -> 弾く曲, 宿に泊まる -> 泊まった宿).
    static bool ObjectLike(const wchar_t* particles) {
        std::wstring_view spec(particles);
        if (spec.empty() || spec == L"*") return true;
        size_t pos = 0;
        while (pos <= spec.size()) {
            size_t slash = spec.find(L'/', pos);
            if (slash == std::wstring_view::npos) slash = spec.size();
            std::wstring_view p = spec.substr(pos, slash - pos);
            if (p == L"を" || p == L"が" || p == L"に") return true;
            pos = slash + 1;
        }
        return false;
    }

    // あった / あって / あったら ... of a 会う / 合う / 遭う row: the same reading as the far more frequent ある.
    static bool LooksLikeAru(const AddyCollocLemma& e, std::wstring_view rest) {
        // (v1.2.8 aruTeiru: ある has no ている form, so あっている / あってる / あってた are 会う / 合う: サイズは|合っている)
        if (gCollocationOptions.aruTeiru && rest.size() >= 3 && rest.substr(0, 2) == L"って" &&
            (rest[2] == L'い' || rest[2] == L'る' || (rest[2] == L'た' && rest.substr(0, 4) != L"ってたま"))) return false;
        return e.klass == L'w' && e.sr[0] == L'あ' && e.sr[1] == 0 && !rest.empty() && rest[0] == L'っ';
    }

    // The deciding word of a lemma row is ある / ない / なる / いる / できる (see DecideFirst, lightPartner).
    static bool IsUniversalLemma(const AddyCollocLemma& e) {
        std::wstring_view sr(e.sr);
        if (e.klass == L'r') return sr == L"あ" || sr == L"な";
        if (e.klass == L'i') return sr == L"な";
        if (e.klass == L'1') return sr == L"い" || sr == L"でき";
        return false;
    }

    bool LemmaStarts(const AddyCollocLemma& e, std::wstring_view clause) const {
        std::wstring_view sr(e.sr);
        if (clause.size() <= sr.size() || clause.substr(0, sr.size()) != sr) return false;
        return !IsAdverbLookalike(clause) && ConjOk(e.klass, clause.substr(sr.size()), sr.size());
    }

    CollocationTable() {
        const size_t n = sizeof(kAddyCollocations) / sizeof(kAddyCollocations[0]);
        for (size_t i = 1; i < n; ++i) {
            const AddyCollocation& e = kAddyCollocations[i];
            std::wstring_view ar(e.ar), br(e.br);
            if (ar.empty() || br.size() < 2 || !e.as[0] || !e.bs[0]) continue;
            _byAr[ar].push_back((uint32_t)i);
            _byBr[br].push_back((uint32_t)i);
            if (ar.size() > _maxAr) _maxAr = ar.size();
            if (br.size() > _maxBr) _maxBr = br.size();
            ++_count;
        }
        const size_t m = sizeof(kAddyCollocLemmas) / sizeof(kAddyCollocLemmas[0]);
        for (size_t i = 1; i < m; ++i) {
            const AddyCollocLemma& e = kAddyCollocLemmas[i];
            std::wstring_view ar(e.ar), sr(e.sr);
            if (ar.empty() || sr.empty() || !e.as[0] || !e.ss[0]) continue;
            _lemByAr[ar].push_back((uint32_t)i);
            _lemByStem[sr].push_back((uint32_t)i);
            if (ar.size() > _maxLemAr) _maxLemAr = ar.size();
            if (sr.size() > _maxStem) _maxStem = sr.size();
            ++_lemCount;
        }
    }

    static bool IsKanji(wchar_t c) { return (c >= 0x4E00 && c <= 0x9FFF) || c == 0x3005; }
    static bool IsKatakana(wchar_t c) { return c >= 0x30A1 && c <= 0x30FC; }

    // The sentence without the clause `self` (a space stands in its place), as the whole-sentence conversion wrote it.
    static std::wstring OtherClauses(const std::vector<std::wstring>& clauses, const std::vector<std::wstring>& surfaces,
                                     size_t self) {
        std::wstring others;
        for (size_t k = 0; k < clauses.size(); ++k) {
            if (k == self) { others.push_back(L' '); continue; }
            others += (k < surfaces.size() && !surfaces[k].empty()) ? surfaces[k] : clauses[k];
        }
        return others;
    }

    // Is the word (reading `wr`, spelling `ws`) one of the words of the other clauses? Either the whole-sentence
    // conversion wrote it (as a word of its own: 生産 does not count inside 生産性), or a clause reads `wr` + particle.
    static bool WordInSentence(const std::vector<std::wstring>& clauses, const std::vector<std::wstring>& surfaces,
                               size_t self, const std::wstring& others, std::wstring_view wr, std::wstring_view ws) {
        if (ContainsWord(others, ws)) return true;
        if (wr.size() < 2) return false;
        for (size_t k = 0; k < clauses.size(); ++k) {
            if (k == self) continue;
            const std::wstring& c = clauses[k];
            if (c.size() < wr.size() || std::wstring_view(c).substr(0, wr.size()) != wr) continue;
            std::wstring_view rest = std::wstring_view(c).substr(wr.size()), base;
            // (v1.2.8 starSuru: or the word + the copula, さいけん|だ)
            if (!SplitParticle(rest, base) && !(gCollocationOptions.starSuru && IsCopula(rest))) continue;
            if (rest.empty() && k + 1 < clauses.size() && k + 1 != self) {
                // せいさん|せいの: the next clause may be a suffix of this word (生産性)
                if (k + 1 >= surfaces.size() || surfaces[k + 1].empty() || IsKanji(surfaces[k + 1][0])) continue;
            }
            return true;
        }
        return false;
    }

    // `text` contains `word` as a word of its own: 生産 in 生産を, not in 生産性 / 再生産; カメラ, not カメラマン.
    static bool ContainsWord(std::wstring_view text, std::wstring_view word) {
        if (word.empty()) return false;
        auto glued = [](wchar_t a, wchar_t b) { return (IsKanji(a) && IsKanji(b)) || (IsKatakana(a) && IsKatakana(b)); };
        for (size_t pos = text.find(word); pos != std::wstring_view::npos; pos = text.find(word, pos + 1)) {
            const size_t end = pos + word.size();
            if (pos > 0 && glued(text[pos - 1], word.front())) continue;
            if (end < text.size() && glued(word.back(), text[end])) continue;
            return true;
        }
        return false;
    }

    // rest = "" | particle | particle + は/も (には, でも, からは ...). `base` = the particle without は/も.
    static bool SplitParticle(std::wstring_view rest, std::wstring_view& base) {
        static constexpr std::wstring_view kParticles[] = {
            L"を", L"が", L"に", L"で", L"は", L"も", L"の", L"と", L"へ", L"から", L"まで", L"より", L"や"};
        base = rest;
        if (rest.empty()) return true;
        for (auto p : kParticles) if (rest == p) return true;
        if (rest.size() >= 2 && (rest.back() == L'は' || rest.back() == L'も')) {
            std::wstring_view head = rest.substr(0, rest.size() - 1);
            static constexpr std::wstring_view kCompound[] = {L"に", L"で", L"と", L"へ", L"から", L"まで", L"より"};
            for (auto p : kCompound) if (head == p) { base = head; return true; }
        }
        return false;
    }

    // v1.2.7: the text after a noun without its honorific suffix (獣医|さんを -> を, お客|様に -> に).
    static std::wstring_view SkipHonorific(std::wstring_view as, std::wstring_view after) {
        if (as.empty() || !(IsKanji(as.back()) || IsKatakana(as.back()))) return after;
        static constexpr std::wstring_view kSuffix[] = {L"さん", L"さま", L"様", L"ちゃん", L"くん", L"君"};
        for (auto s : kSuffix) if (after.size() > s.size() && after.substr(0, s.size()) == s) return after.substr(s.size());
        return after;
    }

    static std::wstring_view SkipHonorificKana(std::wstring_view rest) {
        if (!gCollocationOptions.honorific) return rest;
        static constexpr std::wstring_view kSuffix[] = {L"さん", L"さま", L"ちゃん", L"くん"};
        for (auto s : kSuffix) if (rest.size() > s.size() && rest.substr(0, s.size()) == s) return rest.substr(s.size());
        return rest;
    }

    static bool HasStar(const wchar_t* particles) {
        for (const wchar_t* p = particles; *p; ++p) if (*p == L'*') return true;
        return false;
    }

    static bool ParticleAllowed(const wchar_t* particles, std::wstring_view base, bool relaxOk = true) {
        std::wstring_view spec(particles);
        if (spec.empty()) return true; // default set (already validated by SplitParticle), or no particle
        bool objectOrSubject = false;
        size_t pos = 0;
        while (pos <= spec.size()) {
            size_t slash = spec.find(L'/', pos);
            if (slash == std::wstring_view::npos) slash = spec.size();
            std::wstring_view p = spec.substr(pos, slash - pos);
            if (p == L"-" ? base.empty() : p == base) return true;
            if (p == L"を" || p == L"が") objectOrSubject = true;
            pos = slash + 1;
        }
        // v1.2.3: in speech を / が are dropped or replaced by は / も (写真撮って, 犬は飼ってない, 熱も測った).
        if (objectOrSubject && relaxOk && gCollocationOptions.relaxParticles && (base.empty() || base == L"は" || base == L"も")) return true;
        return false;
    }

    // v1.2.8 (explicitParticles): the row lists `rest` itself as its particle: な (過度な|負担), か, として, への, からの,
    // and the compound ones the default split reduces to their base (には, にも, でも, とも). Without this a row naming
    // such a particle could never hold (SplitParticle does not produce it, or produces only に / で / と).
    static bool ExplicitParticle(const wchar_t* particles, std::wstring_view rest) {
        if (!gCollocationOptions.explicitParticles || rest.empty() || rest.size() > 3) return false;
        std::wstring_view spec(particles);
        size_t pos = 0;
        while (pos < spec.size()) {
            size_t slash = spec.find(L'/', pos);
            if (slash == std::wstring_view::npos) slash = spec.size();
            if (spec.substr(pos, slash - pos) == rest) return true;
            pos = slash + 1;
        }
        return false;
    }

    // The reading after the first word is no default particle, but a row may still name it (or it is する).
    static bool ExtraRestPossible(std::wstring_view rest) {
        if (rest.empty()) return false;
        if (gCollocationOptions.explicitParticles && rest.size() <= 3) return true;
        return gCollocationOptions.suruLink && (rest == L"する" || rest == L"した");
    }

    // DecideFirst: does the reading after the first word fit the row's particles?
    static bool FirstParticleOk(bool stdPart, std::wstring_view base, std::wstring_view rest, const wchar_t* particles,
                                const wchar_t* as, const wchar_t* bs, bool relaxOk) {
        if (stdPart && ParticleAllowed(particles, base, relaxOk)) return true;
        if (ExplicitParticle(particles, rest)) return true;
        return bs && (rest == L"する" || rest == L"した") && SuruLinkOk(particles, as, bs);
    }

    // v1.2.8 (suruLink): A + する / した right before the noun B (辞職する|意向, 証明する|書類) is the relation the row
    // writes as A の B or A B: only a Kanji noun A (a する-verb) and a noun B, and a row that allows の or no particle.
    static bool SuruLinkOk(const wchar_t* particles, const wchar_t* as, const wchar_t* bs) {
        if (!gCollocationOptions.suruLink) return false;
        size_t n = 0;
        for (; as[n]; ++n) if (!IsKanji(as[n])) return false;
        if (n < 2 || !bs[0]) return false;
        for (const wchar_t* p = bs; *p; ++p) if (!(IsKanji(*p) || IsKatakana(*p))) return false;
        std::wstring_view spec(particles);
        if (spec.empty() || HasStar(particles)) return false;
        return ParticleAllowed(particles, L"の", false) || ParticleAllowed(particles, L"", false);
    }

    static bool AllKanji(const wchar_t* s) {
        if (!*s) return false;
        for (; *s; ++s) if (!IsKanji(*s)) return false;
        return true;
    }

    // v1.2.8 (verbGap): the gap between the first word's particle and the second word is a verb (お金を|借りる|ために,
    // 資料を|読んだ|あと): the first word belongs to that verb, not to the second word. Plain forms ending in る / た / だ
    // after a Kanji or a verb ending (また, まだ, あした are adverbs / nouns).
    static bool VerbGap(std::wstring_view gap) {
        if (!gCollocationOptions.verbGap || gap.size() < 2) return false;
        const wchar_t last = gap.back(), before = gap[gap.size() - 2];
        if (last == L'る') return IsKanji(before) || std::wstring_view(L"いきぎしじちにひびみりえけげせぜてでねべめれ").find(before) != std::wstring_view::npos;
        if (last == L'た' || last == L'だ') return IsKanji(before) || std::wstring_view(L"っいんべめれせえけてねげぎじ").find(before) != std::wstring_view::npos;
        return false;
    }

    static bool HasKanjiOrKatakana(std::wstring_view s) {
        for (wchar_t c : s) if (IsKanji(c) || IsKatakana(c)) return true;
        return false;
    }

    static bool IsKanaTail(std::wstring_view s) {
        for (wchar_t c : s) if (!((c >= 0x3041 && c <= 0x3096) || c == L'ー')) return false;
        return true;
    }

    // 締め切り -> 締切り, 締切; 打ち合わせ -> 打合わせ, 打合せ, 打合 (only for a word with okurigana between two Kanji).
    static std::vector<std::wstring> OkuriganaVariants(std::wstring_view as) {
        std::vector<std::wstring> out;
        auto hira = [](wchar_t c) { return c >= 0x3041 && c <= 0x3096; };
        size_t lastKanji = std::wstring_view::npos;
        for (size_t i = 0; i < as.size(); ++i) if (IsKanji(as[i])) lastKanji = i;
        if (lastKanji == std::wstring_view::npos || !IsKanji(as[0])) return out;
        std::wstring inner; // the Hiragana between Kanji dropped
        bool dropped = false;
        for (size_t i = 0; i <= lastKanji; ++i) {
            if (hira(as[i])) {
                // (a particle inside the row's word is no okurigana: 手に入, 目の前)
                if (std::wstring_view(L"のにがをはへとでもや").find(as[i]) != std::wstring_view::npos) return out;
                dropped = true;
                continue;
            }
            inner.push_back(as[i]);
        }
        if (!dropped) return out;
        const std::wstring_view tail = as.substr(lastKanji + 1);
        for (wchar_t c : tail) if (!hira(c)) return out;
        out.push_back(inner + std::wstring(tail));
        if (tail.size() >= 2) out.push_back(inner + std::wstring(tail.substr(tail.size() - 1)));
        if (!tail.empty()) out.push_back(inner);
        return out;
    }

    static bool IsNumeralKanji(wchar_t c) {
        return std::wstring_view(L"〇一二三四五六七八九十百千万億何数幾両半").find(c) != std::wstring_view::npos;
    }

    // する-forms after a Kanji noun (せんたく|したら, よやく|して).
    static bool IsSuruForm(std::wstring_view rest) {
        static constexpr std::wstring_view kForms[] = {L"した", L"して", L"しま", L"しな", L"しよ", L"しちゃ", L"する", L"すれ",
                                                       L"させ", L"され", L"せず"};
        for (auto f : kForms) if (rest.size() >= f.size() && rest.substr(0, f.size()) == f) return true;
        return rest == L"し";
    }

    // The copula after a noun (さいけん|だ, ほうしん|です).
    static bool IsCopula(std::wstring_view rest) {
        if (rest == L"だ" || rest == L"だよ" || rest == L"だね" || rest == L"なら") return true;
        static constexpr std::wstring_view kForms[] = {L"です", L"でし", L"だっ", L"だろ", L"じゃ", L"であ"};
        for (auto f : kForms) if (rest.size() >= f.size() && rest.substr(0, f.size()) == f) return true;
        return false;
    }

    // v1.2.8 (starSuru): the whole-sentence conversion wrote the clause as the same verb form with another Kanji
    // (努めますので for つとめますので, the row says 務め): its Kana tail is the row's okurigana + the rest of the reading.
    // (春休みは is no form of 貼る: its tail みは is not る + やすみは.)
    static bool SameFormOtherKanji(std::wstring_view sf, const AddyCollocLemma& e, std::wstring_view clause) {
        size_t k = 0;
        while (k < sf.size() && IsKanji(sf[k])) ++k;
        std::wstring_view ss(e.ss), sr(e.sr);
        size_t sk = 0;
        while (sk < ss.size() && IsKanji(ss[sk])) ++sk;
        if (k == 0 || sk == 0 || clause.size() < sr.size()) return false;
        std::wstring tail(ss.substr(sk));
        tail.append(clause.substr(sr.size()));
        return !tail.empty() && sf.substr(k) == tail;
    }

    // Does `prev` end with `as` + particle + (short gap)? `br` = the reading of the second word.
    static bool FollowsFirstWord(const wchar_t* asz, const wchar_t* particles, const wchar_t* br, const std::wstring& prev,
                                 bool relaxOk = true, const wchar_t* bsz = nullptr, bool variants = true) {
        std::wstring_view as(asz);
        size_t pos = prev.rfind(as);
        if (pos == std::wstring::npos) {
            // v1.2.8 (okuriVariant): the whole-sentence draft of an earlier clause may write the word with less
            // okurigana than the row (締切が|一週間|のびました, row 締め切り + 延び; 申込, 打合せ).
            if (variants && gCollocationOptions.okuriVariant) {
                for (const std::wstring& v : OkuriganaVariants(as))
                    if (FollowsFirstWord(v.c_str(), particles, br, prev, relaxOk, bsz, false)) return true;
            }
            return false;
        }
        // 日 inside 毎日, 火 inside 花火: a one-kanji word glued to a kanji before it is part of another word.
        // (v1.2.8 numeralCounter: not a counter after a numeral, 九時|以降, 三針|縫った, 三棟が|全焼)
        if (as.size() == 1 && IsKanji(as[0]) && pos > 0 && IsKanji(prev[pos - 1]) &&
            !(gCollocationOptions.numeralCounter && IsNumeralKanji(prev[pos - 1]))) return false;
        std::wstring_view after = std::wstring_view(prev).substr(pos + as.size());
        if (gCollocationOptions.honorific) after = SkipHonorific(as, after);
        // v1.2.8: a particle only the row names (過度な|負担, 主将として|チーム), and A + する right before the noun B
        // (辞職する|意向 = 辞職の意向).
        if (ExplicitParticle(particles, after)) return true;
        if (bsz && (after == L"する" || after == L"した") && SuruLinkOk(particles, asz, bsz)) return true;
        // A comma where the particle was dropped (シフト、代わってくれる): like は, it stands only for a dropped を / が
        // (a row for に / で does not hold: 先方、遅れて is not 先方に送れて).
        if (gCollocationOptions.commaAny && after == L"、" && IsSpecific(asz) && ParticleAllowed(particles, L"は", relaxOk)) return true;
        // って right after the converted noun (冷蔵庫って|重い) is the topic は; only for a noun written in Kanji / Katakana,
        // so that あさって / やって are never read this way.
        if (gCollocationOptions.topicTte && after == L"って" && (IsKanji(as.back()) || IsKatakana(as.back())) &&
            ParticleAllowed(particles, L"は", relaxOk)) return true;
        if (after.size() > 3 + kMaxGap) return false;
        // longest particle first
        for (size_t plen = after.size() < 3 ? after.size() : 3;; --plen) {
            std::wstring_view part = after.substr(0, plen), base;
            std::wstring_view gap = after.substr(plen);
            if (SplitParticle(part, base) && ParticleAllowed(particles, base, relaxOk) && gap.size() <= kMaxGap &&
                (plen > 0 || gap.empty()) && GapOk(gap) && !AuxAfterTe(gap, br) && !VerbGap(gap)) return true;
            if (plen == 0) break;
        }
        return false;
    }

    // The gap is a verb in its て form and the second word starts like an auxiliary (写真を|やって|みたい,
    // 荷物を|持って|いく, 資料を|作って|おく): that verb, not the second word, belongs to the first word.
    static bool AuxAfterTe(std::wstring_view gap, std::wstring_view br) {
        if (gap.empty() || br.empty() || (gap.back() != L'て' && gap.back() != L'で')) return false;
        static constexpr std::wstring_view kAux = L"みいくおあしもほ";
        return kAux.find(br[0]) != std::wstring_view::npos;
    }

    // The gap may hold an adverb (たくさん, 少し, よく) but no punctuation and no second particle-marked phrase.
    static bool GapOk(std::wstring_view gap) {
        for (wchar_t c : gap) {
            if (c == L'、' || c == L'。' || c == L'を' || c == L'が' || c == L'？' || c == L'！' || c == L' ') return false;
        }
        return true;
    }

    std::unordered_map<std::wstring_view, std::vector<uint32_t>> _byAr, _byBr, _lemByAr, _lemByStem;
    size_t _maxAr = 0, _maxBr = 0, _count = 0;
    size_t _maxLemAr = 0, _maxStem = 0, _lemCount = 0;
};
