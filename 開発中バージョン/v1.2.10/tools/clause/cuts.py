r"""Addy IME v1.2.10: where the sentences are cut into clauses (文節の切れ目). Sentence scores do not see this: 三|か月 and 三か月 are
the same text, but the arrow keys stop once more and the candidates are those of か月 alone.

  python -I -X utf8 cuts.py v129 v1210 [d2,d3,...]     tags of tools\sim\out_ev_<tag>_<set>.tsv (default sets d2 - d11)

Prints counts only: all clauses; a numeral cut from its counter; clauses that are only particles or auxiliaries (修理|に);
ほど, くらい, 以上, 以内 on their own (these are left alone on purpose, see JoinClauses1210 in Dictionary.h).
"""
import os, re, sys

HERE = os.path.dirname(os.path.abspath(__file__))
SIM = os.path.join(HERE, "..", "sim")
DIGITS = "一二三四五六七八九十百千万億兆〇数何0-9０-９"
NUMERAL = re.compile(rf"^[約第計全]?[{DIGITS}]+$")
LEADING = re.compile(rf"^[約第計全]?[{DIGITS}]+")
COUNTER = re.compile(r"^(回|階|か月|ヶ月|カ月|か所|日|年|人|個|本|枚|台|時|分|秒|円|度|割|件|冊|杯|匹|歳|週|番|名|泊|錠|条|曲|点|位|話|章|号|室|歩|周|箱|袋|皿|種|組|束|軒|社|校|段|倍|代|月|駅|"
                     r"キロ|パーセント|メートル|センチ|ページ|グラム|つ(?![ぁ-ん]))")
NOUN_END = re.compile(r"[一-龥ァ-ヶー々ぁ-んA-Za-z0-9]$")
PARTICLES = set("は が を に で と も の へ や から まで までに までの までは だけ だ です ですが なら ので だから だと "
                "さん さんに さんが さんの さんは さんと さんから さんへ ずつ".split())
KEPT = set("ほど くらい ぐらい 以上 以内 以内に 以下".split())


def main(args):
    if len(args) < 1:
        sys.exit(__doc__)
    sets = [f"d{n}" for n in range(2, 12)]
    if len(args) > 1 and re.fullmatch(r"(?:[dcp]\d+|dn|full\d)(?:,(?:[dcp]\d+|dn|full\d))*", args[-1]):
        sets = args.pop().split(",")
    for tag in args:
        clauses = split = whole = alone = kept = 0
        for s in sets:
            for line in open(os.path.join(SIM, f"out_ev_{tag}_{s}.tsv"), encoding="utf-8"):
                row = line.rstrip("\n").split("\t")
                first = [c.split("/")[0].split("{")[0] for c in row[6].split(" || ")]  # first candidate of every clause
                clauses += len(first)
                for a, b in zip(first, first[1:]):
                    if NUMERAL.match(a) and COUNTER.match(b):
                        split += 1
                    elif NOUN_END.search(a) and b in PARTICLES:
                        alone += 1
                    elif a and b in KEPT:
                        kept += 1
                for c in first:
                    rest = LEADING.sub("", c)
                    whole += rest != c and bool(COUNTER.match(rest))
        print(f"{tag:8} clauses {clauses:,}  numeral|counter {split:,} (in one clause {whole:,})  particles alone {alone:,}  ほど etc. alone {kept:,}")


if __name__ == "__main__":
    main(sys.argv[1:])
