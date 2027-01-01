"""Score simulator output. usage: python -I score.py <romaji_in.tsv> <sim_out.tsv> <report.txt> [holdout_cats=comma list]
Expected may contain alternatives for a whole sentence separated by ' || '.
Orthographic variants that are BOTH correct Japanese are normalized before comparison.
"""
import re, sys, collections

VARIANTS = [
    ("分か", "わか"), ("美味し", "おいし"), ("出来", "でき"), ("頂", "いただ"), ("下さ", "くださ"),
    ("致", "いた"), ("沢山", "たくさん"), ("丁度", "ちょうど"), ("色々", "いろいろ"), ("様々", "さまざま"),
    ("子供", "子ども"), ("可愛", "かわい"), ("綺麗", "きれい"), ("素敵", "すてき"), ("宜し", "よろし"),
    ("有難う", "ありがとう"), ("有り難う", "ありがとう"), ("有難", "ありがた"), ("殆ど", "ほとんど"),
    ("既に", "すでに"), ("無い", "ない"), ("無く", "なく"), ("無かっ", "なかっ"), ("良い", "いい"),
    ("良かっ", "よかっ"), ("良く", "よく"), ("凄", "すご"), ("駄目", "ダメ"), ("だめ", "ダメ"),
    ("嬉し", "うれし"), ("面倒臭", "面倒くさ"), ("めんどくさ", "面倒くさ"), ("お早う", "おはよう"),
    ("今日は", "今日は"), ("ご免", "ごめん"), ("御免", "ごめん"), ("一緒", "一緒"), ("宜", "よろ"),
    ("頑張", "がんば"), ("ヶ月", "か月"), ("カ月", "か月"), ("ヵ月", "か月"), ("お願い", "お願い"),
    ("付け", "つけ"), ("付い", "つい"), ("付く", "つく"), ("掛け", "かけ"), ("掛か", "かか"),
    ("貰", "もら"), ("揃", "そろ"), ("迄", "まで"), ("程", "ほど"), ("位", "くらい"),
    ("ぐらい", "くらい"), ("達", "たち"), ("然し", "しかし"), ("又", "また"), ("但し", "ただし"),
    ("是非", "ぜひ"), ("全て", "すべて"), ("凡て", "すべて"), ("何故", "なぜ"), ("沢", "たく"),
    ("仕舞", "しま"), ("欲し", "ほし"), ("ください", "ください"), ("取り敢えず", "とりあえず"),
    ("流石", "さすが"), ("矢張り", "やはり"), ("勿論", "もちろん"), ("滅茶苦茶", "めちゃくちゃ"),
    ("寝坊", "寝坊"), ("お疲れさま", "お疲れ様"), ("おつかれさま", "お疲れ様"), ("お疲れ様", "お疲れ様"),
    ("ありがとう", "ありがとう"), ("出来る", "できる"), ("済み", "すみ"), ("す見", "すみ"),
    ("纏め", "まとめ"), ("見難", "見にく"), ("易い", "やすい"), ("難い", "にくい"), ("位置", "位置"),
    ("時々", "ときどき"), ("時折", "ときおり"), ("一寸", "ちょっと"), ("早速", "さっそく"),
    ("改めて", "あらためて"), ("宜しく", "よろしく"), ("お待ち", "お待ち"), ("頃", "ころ"),
    ("ころ", "ころ"), ("こども", "子ども"), ("友だち", "友達"), ("ともだち", "友達"),
    ("お腹", "おなか"), ("お風呂", "お風呂"), ("ご飯", "ごはん"), ("御飯", "ごはん"),
    ("お茶", "お茶"), ("会える", "会える"), ("お店", "お店"), ("さん", "さん"), ("く無", "くな"),
    # 10k sim: both spellings are standard (newspaper style and MS-IME/Google differ)
    ("後で", "あとで"), ("一昨日", "おととい"), ("明後日", "あさって"), ("少し", "すこし"), ("喉", "のど"),
    ("鞄", "かばん"), ("カバン", "かばん"), ("元に", "もとに"), ("唐揚げ", "から揚げ"), ("カツ丼", "かつ丼"),
    ("寿司", "すし"), ("マンガ", "漫画"), ("売り上げ", "売上"), ("売上げ", "売上"), ("硬", "固"),
    ("過ぎ", "すぎ"), ("取っ", "とっ"), ("挨拶", "あいさつ"), ("ゴミ", "ごみ"), ("有休", "有給"), ("て行っ", "ていっ"), ("て行く", "ていく"), ("て行き", "ていき"), ("観た", "見た"), ("観て", "見て"), ("観る", "見る"), ("観ま", "見ま"), ("落し", "落とし"), ("締め切り", "締切"), ("締切り", "締切"), ("怪我", "けが"), ("お婆ちゃん", "おばあちゃん"), ("お爺ちゃん", "おじいちゃん"), ("受け付け", "受付"), ("目眩", "めまい"), ("縫いぐるみ", "ぬいぐるみ"),
    # round 2 (new 10k corpus): both spellings standard
    ("探し", "さがし"), ("探す", "さがす"), ("探せ", "さがせ"), ("取る", "とる"), ("取り", "とり"), ("賑やか", "にぎやか"), ("マジ", "まじ"),
    ("朝イチ", "朝一"), ("持っ", "もっ"), ("ダル", "だる"), ("面白", "おもしろ"), ("椅子", "いす"), ("可哀そう", "かわいそう"),
    ("可哀想", "かわいそう"), ("入り口", "入口"), ("受けつけ", "受付"), ("見積り", "見積もり"), ("本当に", "ほんとうに"), ("て行け", "ていけ"), ("上げ", "あげ"), ("痒", "かゆ"), ("載せ", "のせ"),
    # round 3 (third 10k corpus): both spellings standard
    ("た後", "たあと"), ("だ後", "だあと"), ("人参", "にんじん"), ("ニンジン", "にんじん"), ("ネギ", "ねぎ"), ("キノコ", "きのこ"),
    ("ジャガイモ", "じゃがいも"), ("茄子", "なす"), ("ナス", "なす"), ("この度", "このたび"), ("風邪を引", "風邪をひ"), ("恐れ", "おそれ"),
    ("突き当り", "突き当たり"), ("茹で", "ゆで"), ("真面目", "まじめ"), ("ひと口", "一口"), ("音楽を聴", "音楽を聞"), ("優し", "やさし"),
    ("ごろ", "ころ"), ("褒め", "ほめ"), ("つめの", "つ目の"), ("一つ目", "ひとつ目"), ("二つ目", "ふたつ目"), ("三つ目", "みっつ目"),
    ("申し込み書", "申込書"), ("で行け", "でいけ"), ("たまご", "卵"), ("玉子", "卵"), ("盛付け", "盛りつけ"), ("みじん切り", "みじん切り"),
]
FORMAL = [("事", "こと"), ("物", "もの"), ("為", "ため"), ("所", "ところ"), ("時", "とき"), ("訳", "わけ"),
          ("筈", "はず"), ("様", "よう"), ("中", "じゅう")]
KANJI = r"[一-鿿々]"


def norm(s):
    s = s.replace("　", "").replace(" ", "")
    s = s.replace("！", "!").replace("？", "?")
    for a, b in VARIANTS:
        s = s.replace(a, b)
    # formal nouns written in kanji only when standalone (not part of a kanji compound)
    for a, b in FORMAL[:-2]:
        s = re.sub(rf"(?<!{KANJI}){a}(?!{KANJI})", b, s)
    return s


def lev(a, b):
    prev = list(range(len(b) + 1))
    for i, ca in enumerate(a, 1):
        cur = [i]
        for j, cb in enumerate(b, 1):
            cur.append(min(prev[j] + 1, cur[j - 1] + 1, prev[j - 1] + (ca != cb)))
        prev = cur
    return prev[-1]


def main():
    src, simout, rep = sys.argv[1:4]
    holdout = set(sys.argv[4].split(",")) if len(sys.argv) > 4 and sys.argv[4] else set()
    cats = [l.rstrip("\n").split("\t")[3] for l in open(src, encoding="utf-8") if l.strip()]
    rows = [l.rstrip("\n").split("\t") for l in open(simout, encoding="utf-8") if l.strip()]
    assert len(cats) == len(rows), (len(cats), len(rows))
    stat = collections.defaultdict(lambda: [0, 0, 0, 0])  # ok, n, charErr, charTotal
    fails = []
    for cat, r in zip(cats, rows):
        raw, kana, exp, got, path, clauses, cands = (r + [""] * 7)[:7]
        alts = [norm(e) for e in exp.split(" || ")]
        g = norm(got)
        ok = g in alts
        best = min(alts, key=lambda a: lev(a, g))
        e = lev(best, g)
        for key in (cat, "__ALL__", "__HOLDOUT__" if cat in holdout else "__DEV__"):
            st = stat[key]; st[0] += ok; st[1] += 1; st[2] += e; st[3] += len(best)
        if not ok:
            fails.append((cat, kana, exp, got, path, clauses, cands))
    with open(rep, "w", encoding="utf-8") as f:
        for k in sorted(stat, key=lambda k: (not k.startswith("__"), k)):
            ok, n, ce, ct = stat[k]
            f.write(f"{k}\t文一致 {ok}/{n} ({100*ok/n:.1f}%)\t文字正答率 {100*(1-ce/max(ct,1)):.2f}%\n")
        f.write("\n=== 失敗 ===\n")
        for cat, kana, exp, got, path, clauses, cands in fails:
            if cat in holdout and "--show-holdout" not in sys.argv:
                continue
            f.write(f"[{cat}] {kana}\n   期待: {exp}\n   結果: {got}   ({path}: {clauses})\n   候補: {cands}\n")
    a = stat["__ALL__"]
    print(f"ALL {a[0]}/{a[1]} ({100*a[0]/a[1]:.1f}%) char {100*(1-a[2]/a[3]):.2f}%")
    for k in ("__DEV__", "__HOLDOUT__"):
        if k in stat:
            s = stat[k]; print(f"{k} {s[0]}/{s[1]} ({100*s[0]/s[1]:.1f}%) char {100*(1-s[2]/s[3]):.2f}%")


if __name__ == "__main__":
    main()
