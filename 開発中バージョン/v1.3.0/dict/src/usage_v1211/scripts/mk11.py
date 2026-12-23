import os, shutil, hashlib
exec(open(os.path.join(os.path.dirname(os.path.abspath(__file__)), "mkgroups.py"), encoding="utf-8-sig").read().split('T = sorted(')[0])
T = sorted(((sum(G[x] for x in v), sorted(v, key=lambda x: -G[x])) for v in S.values()), reverse=True)
H = N + r"\use11"; W12 = [[0, []] for _ in range(12)]; tot = 0
JO = set(open(N + r"\jouyou.txt", encoding="utf-8").read().strip()) | {"々"}
EXC = {"体勢", "性"}
for n, v in T:
    keep = [x for x in v if G[x] >= max(2, 0.02 * n) or sum(1 for (a, b) in C if kan(b) == x and C[(a, b)] >= max(2, 0.03 * n))][:9]
    if len(keep) < 2 or n < 6 or any(c not in JO for x in keep for c in x): 
        keep = [x for x in keep if all(c in JO for c in x)]
        if len(keep) < 2 or n < 6: continue
    q = min(240, max(24, int(1.5 * n / 8) * 8))
    if tot + q > 29200: break
    tot += q; w = min(W12, key=lambda t: t[0]); w[0] += q
    ex = []
    for (a, b), k in C.most_common():
        if kan(a) in keep and kan(b) in keep and len(ex) < 5 and kan(a) != kan(b): ex += [e.split("⇒")[0].strip() for e in EX[(a, b)][:1]]
    w[1].append((q, keep, {x: [s for s, _ in W[x].most_common(4)] for x in keep}, ex))
print(tot, "sentences in", sum(len(w[1]) for w in W12), "groups", [w[0] for w in W12])
for i, (n, gs) in enumerate(W12, 1):
    with open(H + rf"\groups_c{i}.txt", "w", encoding="utf-8", newline="\n") as o:
        for q, keep, sf, ex in gs:
            o.write(f"## {'・'.join(keep)} （{q} 文）\n"); o.write("  形: " + " ／ ".join(f"{x}: {' '.join(sf[x])}" for x in keep) + "\n"); o.write("  いままちがえる例（正しい字）: " + " ｜ ".join(ex) + "\n\n")
    open(H + rf"\words_c{i}.txt", "w").write("")
import glob
raw = open(N + r"\use10\known.bin", "rb").read(); kn = {raw[i:i + 8] for i in range(0, len(raw), 8)}
for f in glob.glob(N + r"\txt10\*.txt") + glob.glob(N + r"\use10\b*_[1-6].txt"):
    for l in open(f, encoding="utf-8"):
        l = l.strip()
        if l and not l.startswith("#"): kn.add(hashlib.md5(l.encode()).digest()[:8])
open(H + r"\known.bin", "wb").write(b"".join(sorted(kn))); shutil.copy(N + r"\use10\check10.py", H + r"\check11.py")
g = open(N + r"\use10\guide10p.md", encoding="utf-8").read(); tail = g[g.index("## 書式と表記"):].replace("check10.py", "check11.py").replace("words_bN.txt", "words_cN.txt")
open(H + r"\guide11.md", "w", encoding="utf-8", newline="\n").write("""# v1.2.11 用例文 第11弾（取りちがえの多い字を、いろいろな相手の語と一緒に）

かな漢字変換で候補を選ぶときに使う「ふつうの日本語では、どの語とどの語が同じ文に出るか」の表を作ります。その材料になる文を書いてください。ここでは、**いまの変換がいちばんよく取りちがえる、読みが同じ字の組**だけを扱います。

## 中身（1 ファイル 400 行、6 ファイルで 2,400 行）
`groups_cN.txt` の `##` の 1 かたまりが 1 組です：`字・字・字（文の数）`、その下に、よく出る形と、いままちがえる例（正しい字で書いてあります）。
- **（文の数）だけ書きます**。中の字どうしで、だいたい同じ数に分けます（ふだんよく書く字は多め、めずらしい字は少なめ。例：漁・猟は少し、測る・計る・量るは多く）。リストの字が、その読みの語でない（人名や切れ端、めったに使わない）ときは、その字を飛ばして、ほかの字にまわします。
- 大事なのは **「その字を決める相手の語」をできるだけ広く集める**ことです。動詞なら目的語と主語（席を替える、担当が代わる、予定を変える、空気を入れ換える）、名詞なら後ろの動詞・形容詞・前の名詞を、**ふだんの暮らしでいちばんよく出る組み合わせから順に**、毎回ちがう語で書きます。同じ相手の語は、その字では 2 回まで。
- その字は、いろいろな形で使います：言い切り、過去、否定、て形、たい、ている、可能、受け身、連体（描いた絵）、名詞（描き方、替え、貼り紙）、複合語（書き直す、張り切る、聴き取る）。
- 1 文は 6〜30 文字。短い文（6〜15 文字）を半分くらい。言い切り、話し言葉、丁寧な文、途中までの文、名詞止めをまぜます。**その文だけを見て、どの字かが決まる**文にします。どちらの字でも通る文は書きません。
- 例の文はそのまま書かないこと。実在の人や会社、本当かどうか分からない事件は書きません。
- 組の前に `# 字 字 字` の行を入れてください。文の数が余ったら、自分の組のうち大事だと思うものに足します。

""" + tail)
print(open(H + r"\groups_c1.txt", encoding="utf-8").read()[:1800])
