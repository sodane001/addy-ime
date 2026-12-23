r"""clean.py <out folder> <pattern ...> : copies the usage texts of v1.2.11 and writes the few unusual spellings the usual way (貴方 -> あなた, 流石 -> さすが); no line is added or left out"""
import os, re, sys, glob, collections
N = os.path.dirname(os.path.abspath(__file__)); out = sys.argv[1]; os.makedirs(out, exist_ok=True)
MAP = """不充分 不十分|充分 十分|危険個所 危険箇所|個所 箇所|滅茶苦茶 めちゃくちゃ|目茶苦茶 めちゃくちゃ|貴方 あなた|貴女 あなた|情況 状況|磨耗 摩耗|佳い いい|醒ま 覚ま|今観て 今見て|可哀相 かわいそう|買物 買い物|芳ばし 香ばし|気怠 けだる|塩っぱ しょっぱ|物足ら 物足り|締めこ 締め込|艶かし なまめかし|俺達 俺たち|夜毎 夜ごと|流石 さすが|微睡 まどろ|近付 近づ|聴こえ 聞こえ|浮腫む むくむ|浮腫ん むくん|墜ちる 落ちる|墜ちた 落ちた|長閑 のどか|苛つ いらつ|虐め いじめ|能くする よくする|遠退 遠の|太々し ふてぶてし|捻れ ねじれ|拘わら かかわら|見詰め 見つめ|棚引 たなび|滅多 めった|相応し ふさわし|哀し 悲し|零れ こぼれ|不味 まず|殖や 増や|浄め 清め|旧い 古い|善い 良い|早目 早め|余程 よほど|未だに いまだに|組合せ 組み合わせ|色合せ 色合わせ|売上げ 売り上げ|塩から 塩辛|遂に ついに|後程 後ほど|凄い すごい|凄く すごく|無理矢理 無理やり|殊更 ことさら|咲き揃 咲きそろ|口煩 口うるさ|居付 居つ|剝げ はげ|寛げ くつろげ|抱き着 抱きつ|満更 まんざら|惨たら むごたら|堪えが 耐えが|照れ臭 照れくさ|切り拓 切り開|問い質 問いただ|付いて回 ついて回|擦り付 擦りつ|出来る できる|色々 いろいろ|丁度 ちょうど|但し ただし|然し しかし|煙草 たばこ|硝子 ガラス|頁 ページ|溜ま たま|溜め ため|珈琲 コーヒー|機器毎 機器ごと|色毎 色ごと|直ぐ すぐ|以て もって|全て すべて|既に すでに|玉葱 玉ねぎ|原型をとどめ 原形をとどめ|満点の星空 満天の星空"""
P = [m.split(" ") for m in MAP.split("|")]; C = collections.Counter(); n = 0
# (not inside a longer word)
KEEP = {"十分": None}
SKIP = re.compile("不味い水道|上品質|直ぐ様")
for pat in sys.argv[2:]:
    for f in sorted(glob.glob(pat)):
        L = open(f, encoding="utf-8-sig").read().split("\n")
        for i, l in enumerate(L):
            if l.startswith("#") or not l.strip(): continue
            n += 1; m = l
            for a, b in P:
                if a in m:
                    if a == "全て" and "全て" in m and re.search("[一-鿿]全て", m): continue
                    if a == "既に" and re.search("[一-鿿]既に", m): continue
                    C[a] += 1; m = m.replace(a, b)
            L[i] = m
        open(os.path.join(out, os.path.basename(f)), "w", encoding="utf-8", newline="\n").write("\n".join(L))
print(n, "sentences,", sum(C.values()), "spellings changed:", " ".join(f"{k}:{v}" for k, v in C.most_common()))
