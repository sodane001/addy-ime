"""Turn the report of `lm_fold fold` into dict/src/stat_fold_v121.tsv (extra rows for build_v121_stat.py).

    python -I -X utf8 lm_fold_filter.py <fold_report.tsv> <out stat_fold.tsv> --margin 500 --margin-word 300
                                        --max-delta 2500 [--unreachable out_list.tsv] [--dropped out_list.tsv]

How to regenerate (the base model must be built WITHOUT the fold file, WITH stat_prior_v121.tsv):
    python -I -X utf8 dict\\src\\build_v121_stat.py <mozc_dict_dir> <mozc_oss_dir> tools\\sim\\statdev\\addy_stat.bin dict\\src\\stat_prior_v121.tsv
    tools\\sim\\lm_fold.exe fold tools\\sim\\statdev <fold_report.tsv>          (statdev also holds addy_lm.bin)
    python -I -X utf8 tools\\sim\\lm_fold_filter.py <fold_report.tsv> dict\\src\\stat_fold_v121.tsv --margin 500 --margin-word 300 --max-delta 2500

Every kept row becomes one token  reading \t surface \t cost \t lid \t rid  whose cost makes the isolated reading
convert to Addy's surface with `margin` to spare. A one-word target is therefore a lower unigram cost of that
word; a several-word target (降っ+て) is a compound token that only fires on exactly that reading.

Which side is right was judged by reading the disagreements (all 393 with a reading of <= 4 kana, 480 sampled
longer ones). addy_lm.bin turned out to be mostly machine-made "place/season x noun" pairs and generated
conjugations, so whole classes are dropped:
  latin      target has Latin letters (Word用, 春Excel): a forced English spelling
  variant    both spellings are the same word for score.py (蕎麦/そば is added here: そば is the common one)
  short      reading of 1-2 kana (て->手, は->歯, なく->泣く): a unigram shift there hits particles and auxiliaries
  combo-suffix  noun-class entry spelled by 2+ words whose last word is a one-character suffix: 三重内 for みえない,
             佐賀内 for さがない, 高知区 for こうちく, 成田区 for なりたく, 写真後, 関大用 (the other machine-made
             pairs, 滋賀チャット / 夜ビール / 映画ジム, are kept: they only fire on exactly that reading; --no-combo
             drops them all); also pairs built on a word judged wrong below (胡椒, 精算, 豊田 for トヨタ)
  far        the model is more than --max-delta away from Addy's choice (降れる for ふれる, 差せる for させる)
  blacklist  reviewed by hand: generated forms that collide with a common word (住もう/相撲, 売らない/占い,
             始めて/初めて, 出そう/だそう), coin-flip homophones (別れ/分かれ, 覚め/冷め, 解け/溶け, 精算/生産),
             non-standard okurigana (落す)
FrequentTop rows are hand-curated in Dictionary.h and are kept unless `variant` or blacklisted.
"""
import argparse
import collections
import importlib.util
import os
import re
import sys

BLACK_READINGS = set("""
はじめて うらない おさない すまない かとう おそう すもう ひこう やこう きこう いたく われながら のみに たった
さそう かそう させる さける ふれる こめる こまれる おわれる かわれる まとう ほろう ふろう へろう へれる ころぼう
こまろう つもう さこう なこう こもう つこう かわこう かわける きらえる おりよう たりよう はこぶね ひろう おもい
つめる はれる ほれる とまれる とまろう だそう でない でないと つらそう もっとも ぜんぜん せいさん せいど こしょう
かんだい めいだい けいおう ほうせい せんとう かわいた ねた おん むり せんたく
""".split())
BLACK_TARGET = re.compile(r"落[さしすせそ]|^怒|別れ|分かれ|覚め|解け|差[さしすせそ]|延ば|気付|^出そう|^出ない|似合え")
LATIN = re.compile(r"[A-Za-zＡ-Ｚａ-ｚ]")
# Verbs with several everyday senses: Addy's kanji is right for one sense only (駅に着いた but 電気がついている,
# 傷がついた; 家に帰る but 形を変える), so the model's neutral choice stays and the sense is left to the
# context rules of the engine. 洗濯 / 選択 is the same kind of pair and sits in BLACK_READINGS.
POLYSEMOUS = [(r"つ", r"着"), (r"かえ", r"帰")]
WHITE_READINGS = {"おしろ"}      # お城: a real word that the one-character-suffix rule would drop
COMBO_BLACK = re.compile("胡椒|関大|名大|慶應|法政|銭湯|精算|精度|華道|高質")
EXTRA_VARIANTS = [("蕎麦", "そば"), ("祭り", "まつり"), ("振込", "振り込み"), ("見積", "見積もり"), ("受取", "受け取り")]


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("report")
    ap.add_argument("out")
    ap.add_argument("--margin", type=int, default=150)
    ap.add_argument("--margin-word", type=int, default=-1,
                    help="margin of one-word targets (a global unigram shift); default = --margin")
    ap.add_argument("--max-delta", type=int, default=1600)
    ap.add_argument("--unreachable", default="")
    ap.add_argument("--dropped", default="")
    ap.add_argument("--no-combo", action="store_true", help="drop every noun-class entry spelled by 2+ words")
    ap.add_argument("--keep-polysemous", action="store_true", help="experiment: keep 着く / 帰る (see POLYSEMOUS)")
    args = ap.parse_args()

    spec = importlib.util.spec_from_file_location("score", os.path.join(os.path.dirname(os.path.abspath(__file__)), "score.py"))
    score = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(score)

    def norm(s):
        s = score.norm(s)
        for a, b in EXTRA_VARIANTS:
            s = s.replace(a, b)
        return s

    why = collections.Counter()
    kept, dropped, unreach = [], [], []
    seen = set()
    rows = [line.rstrip("\n").split("\t") for line in open(args.report, encoding="utf-8")]
    rows.sort(key=lambda c: c[1] != "freq")     # the hand-curated table decides when both have the reading
    for c in rows:
        kind, src, r, s, best = c[0], c[1], c[2], c[3], c[4]
        if kind == "agree":
            why["agree"] += 1
            continue
        if kind == "unreach":
            why["unreachable"] += 1
            unreach.append((r, s, best, c[10], src))
            continue
        delta, cost, lid, rid, pos, n_target = int(c[5]), int(c[6]), int(c[7]), int(c[8]), c[10], int(c[12])
        if r in seen:
            continue
        seen.add(r)
        last_word = re.sub(r"\{[^}]*\}", "", c[14]).replace(" | ", "+").split("+")[-1] if len(c) > 14 else ""
        reason = None
        if LATIN.search(s):
            reason = "latin"
        elif norm(s) == norm(best):
            reason = "variant"
        elif r in BLACK_READINGS or BLACK_TARGET.search(s) or ("洗濯" in s and "選択" in best):
            reason = "blacklist"
        elif not args.keep_polysemous and any(re.match(a, r) and re.match(b, s) for a, b in POLYSEMOUS):
            reason = "polysemous"
        elif r in WHITE_READINGS:
            pass
        elif src != "freq":
            if len(r) <= 2:
                reason = "short"
            elif pos != "6" and n_target >= 2 and args.no_combo:
                reason = "combo"
            elif pos != "6" and n_target >= 2 and (len(last_word) == 1 or COMBO_BLACK.search(s)
                                                   or ("豊田" in s and "トヨタ" in best)):
                reason = "combo-suffix"
            elif delta > args.max_delta:
                reason = "far"
        if reason:
            why[reason] += 1
            dropped.append((reason, r, s, best, delta, src))
            continue
        why["kept " + src + (" verb/adj" if pos == "6" else " noun")] += 1
        margin = args.margin_word if n_target == 1 and args.margin_word >= 0 else args.margin
        kept.append((r, s, cost - margin, lid, rid, best, delta, src))

    with open(args.out, "w", encoding="utf-8", newline="\n") as f:
        f.write("# Addy IME v1.2.1: Addy's own word choices (addy_lm.bin unigrams + Dictionary.h FrequentTop) folded into\n")
        f.write("# the statistical model. GENERATED by tools/sim/lm_fold.exe + lm_fold_filter.py - do not edit by hand;\n")
        f.write("# regenerate after any change of the base model (see the comment at the top of lm_fold_filter.py).\n")
        f.write(f"# margin={args.margin} margin-word={args.margin_word} max-delta={args.max_delta} rows={len(kept)}\n")
        f.write("# reading\tsurface\tcost\tlid\trid\t# model's own choice, how far it was, source\n")
        for r, s, cost, lid, rid, best, delta, src in sorted(kept):
            f.write(f"{r}\t{s}\t{max(-32000, min(32000, cost))}\t{lid}\t{rid}\t# {best} +{delta} {src}\n")
    if args.unreachable:
        with open(args.unreachable, "w", encoding="utf-8", newline="\n") as f:
            f.write("# Addy readings the statistical model cannot spell at all (word missing from the Mozc data)\n")
            f.write("# reading\taddy surface\tmodel output\tlm posClass\tsource\n")
            for row in sorted(unreach):
                f.write("\t".join(row) + "\n")
    if args.dropped:
        with open(args.dropped, "w", encoding="utf-8", newline="\n") as f:
            for row in sorted(dropped):
                f.write("\t".join(str(x) for x in row) + "\n")
    print(" ".join(f"{k}={v}" for k, v in sorted(why.items())), f"-> {len(kept)} rows")


if __name__ == "__main__":
    main()
