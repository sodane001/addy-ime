#pragma once
// v1.2.11: how far to trust a rule that changes a clause after the sentence conversion.
//
// Every rule (collocations, topics, verb and noun lists, notation) was written for sentences that were looked at. On 225,009
// sentences no rule had ever seen, the homophone rules were right about four times out of five. What the ranker, the usage table and
// the statistical model say about the change tells the good cases from the bad ones quite well, so each change is weighed once more:
//
//     z = base + ctx * c + own * o + gap * m + over * max(0, m - 3) + (rank * r + steep * min(0, r + 2), or `unranked`) + un * (the model cannot write the new text)
//
//   r  how much likelier the ranker finds the sentence with the new text (DictionaryEngine::RankOdds1211, nats)
//   c  what the words around say for the new text against the old one (usage table, cost units / 1000, > 0 = for the new one)
//   o  the same for the two texts by themselves
//   m  how much more the statistical model asks for the new text (cost units / 1000)
//
// z < 0: the text before the rule comes back. The numbers are those of a logistic regression over the changes in the 225,009
// sentences and the project's test sentences (dict\src\usage_v1211\trust.py), each with a usage table that lacks the sentence.
#include <algorithm>

namespace AddyTrust {
    enum Kind {
        Other,       // PolishTopCandidate: frames, single words, curated names
        Second,      // a collocation, this clause is its second word (雨が|降る)
        First,       // ... its first word (歯を|磨く)
        Star,        // ... with other clauses between, or by the topic of the sentence
        Weak,        // rules that were wrong as often as right on new sentences
        Net,         // Addy's own list of net words and names (オタク / お宅, ガスト / ガスと)
        Homo,        // nouns by the whole sentence (HomoNoun.h)
        Noun,        // one-Kanji nouns (NounSense.h)
        Verb128, Verb129, Verb1210, // verbs (VerbSense.h)
        KindCount
    };
    struct Weights { double base, ctx, own, gap, over, un, rank, steep, unranked; };
    static constexpr Weights kWeights[KindCount] = { // up to v1.3.1 (ADDY_TUNE trust132=0)
#include "RuleTrust.inc"
    };
    // v1.3.2: the same numbers fitted again, on 38,810 sentences the usage table did not know and the project's test sentences (dict\src\usage_v132)
    static constexpr Weights kWeights132[KindCount] = {
#include "RuleTrust132.inc"
    };
    // ctx, own: cost units (> 0 = for the change); gap: DictionaryEngine::ModelGap1211; odds: RankOdds1211 where the ranker knows
    // (ranked). Returns z: below 0 = take the change back.
    inline double Score(Kind k, double ctx, double own, int gap, bool ranked, double odds, bool v132 = true) {
        const Weights& w = (v132 ? kWeights132 : kWeights)[k];
        const auto clip = [](double x, double a, double b) { return (std::max)(a, (std::min)(b, x)); };
        const bool un = gap > 80000;
        const double m = un || gap < -80000 ? 0.0 : clip(gap / 1000.0, -3.0, 6.0), r = clip(odds, -8.0, 8.0);
        return w.base + w.ctx * clip(ctx / 1000.0, -4.0, 4.0) + w.own * clip(own / 1000.0, -4.0, 4.0) + w.gap * m +
               w.over * (std::max)(0.0, m - 3.0) + (un ? w.un : 0.0) + (ranked ? w.rank * r + w.steep * (std::min)(0.0, r + 2.0) : w.unranked);
    }

    // The same for MS-IME's rendering of a stretch of the sentence against Addy's own (ArbitrateMsWithAddy), z > 0 = take Addy's:
    //
    //     z = base + (who stands where: n, s, m, o) + use * u + cost * c + ... (one of the two is unknown to the model, Addy's has fewer Kanji,
    //         MS-IME left it in Kana, how long the stretch is)
    //
    //   u  how much less usual the ranker or the usage table finds MS-IME's text in this sentence (cost units / 1000)
    //   c  how much dearer it is for the statistical model (cost units / 1000)
    //
    // Fitted on the stretches of the project's test sentences where one of the two is right (dict\src\usage_v1211\tri.py).
    struct MsWeights { double base, n, s, m, o, use, cost, unMs, unAddy, fewer, kana, len; };
    static constexpr MsWeights kMs = {
#include "MsTrust.inc"
    };
    inline double ScoreMs(char why, double use, bool known, int cost, bool unMs, bool unAddy, size_t kanjiMs, size_t kanjiAddy, size_t length) {
        const auto clip = [](double x, double a, double b) { return (std::max)(a, (std::min)(b, x)); };
        return kMs.base + (why == 'n' ? kMs.n : why == 's' ? kMs.s : why == 'm' ? kMs.m : why == 'o' ? kMs.o : 0.0) + kMs.use * clip(use / 1000.0, -10.0, 10.0) +
               (known ? kMs.cost * clip(cost / 1000.0, -10.0, 10.0) : 0.0) + (unMs ? kMs.unMs : 0.0) + (unAddy ? kMs.unAddy : 0.0) +
               (kanjiAddy < kanjiMs ? kMs.fewer : 0.0) + (!kanjiMs && kanjiAddy ? kMs.kana : 0.0) + kMs.len * clip(((double)length - 4.0) / 4.0, -1.0, 3.0);
    }
}
