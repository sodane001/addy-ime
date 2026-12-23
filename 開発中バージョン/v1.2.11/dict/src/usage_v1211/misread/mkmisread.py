r"""mkmisread.py <keys.exe> <addy_stat.bin> <out.inc> : readings people often type instead of the right one (おうきい, とうり, ゆいつ, たいく, そうゆう),
with the words of the statistical dictionary they stand for. cost = the word's own cost + a penalty, and always more than the words that really have this reading."""
import sys, subprocess, re, collections, os, itertools
exe, stat, out = sys.argv[1:4]; T = os.path.dirname(os.path.abspath(out)); PEN = int(sys.argv[4]) if len(sys.argv) > 4 else 2500; KEEP = 1200
FAM = [  # right, wrong, spelling, longest reading, penalty on top
    ("おお", "おう", r"[大多覆概公狼]|おお[きいまげよむ]", 7, 0), ("とおりす", "とうりす", r"通り過", 8, 0), ("とおりぬ", "とうりぬ", r"通り抜", 8, 0), ("とおりか", "とうりか", r"通りか|通り掛", 8, 0), ("とおりま", "とうりま", r"通り魔", 5, 0), ("とお", "とう", r"通|遠(い$|く$|かっ|けれ|さ|出|回|ざか|ざけ|の|吠|すぎ|慮)", 7, 0), ("どお", "どう", r"通り|どおり$", 4, 0), ("みとお", "みとう", r"見通", 7, 0),
    ("こお", "こう", r"[凍氷]", 6, 0), ("こおろぎ", "こうろぎ", r"コオロギ|こおろぎ", 4, 0), ("ほおば", "ほうば", r"頬", 6, 0), ("ほおづえ", "ほうづえ", r"頬", 4, 0), ("ほおぼね", "ほうぼね", r"頬", 4, 0), ("ほおずき", "ほうずき", r"鬼灯|ホオズキ|ほおずき", 4, 0),
    ("ほのお", "ほのう", r"炎", 4, 0), ("もよお", "もよう", r"催", 6, 0), ("とどこお", "とどこう", r"滞", 7, 0), ("いきどお", "いきどう", r"憤", 7, 0), ("いとおし", "いとうし", r"愛お|いとおし", 7, 0),
    ("ゆいいつ", "ゆいつ", r"唯一", 8, -800), ("たいいく", "たいく", r"体育", 8, -300), ("ぜんいん", "ぜいいん", r"全員", 6, -500), ("いちおう", "いちよう", r"一応", 4, 0),
    ("うろおぼえ", "うるおぼえ", r"うろ覚え", 5, -500), ("てもちぶさた", "てもちぶたさ", r"手持ち", 6, -500), ("やむをえ", "やむおえ", r"やむを得", 8, -500),
    ("おねえさん", "おねいさん", r"お姉さん", 5, 0), ("おとうと", "おとおと", r"弟", 5, 0), ("いもうと", "いもおと", r"妹", 5, 0), ("おとうさん", "おとおさん", r"お父さん", 5, 0), ("どうして", "どおして", r"どうして", 4, 0), ("どうぞ", "どおぞ", r"どうぞ", 3, 0), ("もうすぐ", "もおすぐ", r"もうすぐ", 4, 0),
    ("きをつけ", "きおつけ", r"気をつけ|気を付け", 7, -500), ("ございます", "ござます", r"ございます", 5, -500), ("おねがいします", "おねがします", r"お願いします", 7, -500), ("ありがとうございます", "ありがとございます", r"ありがとうございます", 10, -500)]
EXACT = [("そういう", "そうゆう"), ("そういう", "そおゆう"), ("そういう", "そおいう"), ("こういう", "こうゆう"), ("こういう", "こおゆう"), ("こういう", "こおいう"), ("どういう", "どうゆう"), ("どういう", "どおゆう"), ("どういう", "どおいう"), ("ああいう", "ああゆう"), ("という", "とゆう"), ("いう", "ゆう"), ("いっ", "ゆっ"), ("いわ", "ゆわ"), ("おうさま", "おおさま")]
keys = sorted({f[0] for f in FAM} | {a + "=" for a, b in EXACT} | {a + "=" for a, b in EXACT})
PHR = re.compile(r"^(多い|大きい|大きな|多く|おおき[いな]|遠い|遠く)(?!過|す).|^(通る|通り).|大きゅ|おおきゅ|大きっち|大きく.|大さんぽ|券")
GOOD = set("大人数 大赤字 大当たり 大掃除 大晦日 大騒動 大袈裟 大雑把 大仕事 大道具 大旦那 大御所 大地震 大相撲 大番頭 大見出 大広間 大部屋 大海原 大舞台 大一番 大型車 大文字 大時計 大喧嘩 大通".split())
BAD = re.compile(r"^(大猿化|大けいけんち|大損こい|大加工|大司祭|大祭司|大苦悩|大渡海|大繁茂|大打点|大連鎖|大区画|大区分|大首絵|大迂回|大期待|大曲|おおい町|大議論|大展示|大ツム|大ボス|大トリ|大ミス|大アリ|大ウケ|大トロ|大し|大喜|大樹|大川|大沢|大野|大田|大森|大塚|大分|大内|大津|大谷|大村|大原|大場|大平|大竹|大槻|大木|大城|大石|大岩|大井|大江|大浦|大崎|大賀|大垣|大和|大杉|大月|大泉|大西|大友|大庭|大神|大鹿|大州|大洲|大海|大隅|大須|大桑|大畑|大友|大矢|大淀|多|遠|大し|大に|大名|大君|大島|大橋|大山|大宮|大蔵|大判|大関|大滝|大戸|大字|大ゴケ|大シケ|大サビ|大ケガ|大ナタ|大潮|多いい|多い気|多い子|多い家|多ぅ|多う|多し|多から|多そう|多き|大きに|おおき|おおきし|おおきゃ|おおきき|大きき|おおきに|通っとい|多かれ|通者|通ん|通ら?ん|通っぽ|大にし|通用|通しゃ|通りゃ)$")
def run(P):
    open(T + r"\p.txt", "w", encoding="utf-8", newline="\n").write("\n".join(P) + "\n"); subprocess.run([exe, stat, T + r"\p.txt", T + r"\k.tsv"], check=True, stdout=subprocess.DEVNULL)
    return [(c[0], c[1], int(c[2]), int(c[3]), int(c[4])) for c in (l.rstrip("\n").split("\t") for l in open(T + r"\k.tsv", encoding="utf-8"))]
R = run(keys); W = {}
def add(w, s, l, r, c):
    k = (w, s, l, r)
    if c < W.get(k, 99999): W[k] = c
for r, s, l, rid, c in R:
    if 1920 <= l <= 1929 and s != "大阪": continue
    for a, b, p, n, x in FAM:
        if r.startswith(a) and len(r) <= n and c <= (5500 if a == "とお" else 6300) and re.match(p, s) and not BAD.search(s) and (not PHR.search(s) or a.startswith("とおり")) and not (len(r) >= 6 and re.fullmatch("大[一-鿿]{2,}", s) and s not in GOOD):
            v = {b + r[len(a):]}
            if a == "おお" and "どおり" in r: v |= {b + r[2:].replace("どおり", "どうり"), a + r[2:].replace("どおり", "どうり")}
            if a == "みとお" or len(s) > 1 or a not in ("おお",) or s in ("多", "公", "狼"):
                for w in v: add(w, s, l, rid, c + PEN + x)
    for a, b in EXACT:
        if r == a and (re.search("言|云", s) and "云" not in s or s == a or s in ("という", "王様")) and not (a in ("いう", "いっ", "いわ", "いえ", "いお") and "言" not in s): add(b, s, l, rid, c + PEN - (500 if len(a) > 2 else 0))
have = collections.defaultdict(lambda: 99999)
for r, s, l, rid, c in run([w + "=" for w in sorted({k[0] for k in W})]):
    if not 1920 <= l <= 1929: have[r] = min(have[r], c)
L = []; B = {}
for (w, s, l, r), c in W.items():
    c = max(c, have[w] + {'いちよう': 100, 'どうり': 100, 'ゆう': 600, 'ゆっ': 600, 'おうかみ': 0}.get(w, KEEP)) if have[w] < 6500 else c
    if c <= 9500: L.append((w, s, l, r, c))
have2 = [(w, s, l, r, c) for w, s, l, r, c in L if w == "おうすぎ" and s == "多すぎ"]; L += [("とうすぎ", "遠すぎ", l, r, c) for w, s, l, r, c in have2]
# at most four spellings of one reading, the cheapest
G = collections.defaultdict(list)
for x in L: G[x[0]].append(x)
L = sorted(y for v in G.values() for y in sorted(v, key=lambda x: x[4])[:6])
open(out, "w", encoding="utf-8", newline="\n").write("// Generated by mkmisread.py: { reading as typed, word, lid, rid, cost } sorted by reading. Do not edit by hand.\n" + "".join(f'{{ L"{w}", L"{s}", {l}, {r}, {c} }},\n' for w, s, l, r, c in L))
print(len(L), "entries,", len(G), "readings"); print(" ".join(f"{w}→{s}:{c}" for w, s, l, r, c in L if len(w) < 5)[:3500])
