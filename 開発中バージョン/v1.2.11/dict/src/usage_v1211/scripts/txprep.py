r"""txprep.py : makes test sentences from the texts written for the usage table (52,803): their reading by reader.exe, ten folds of neighbouring lines.
tx\f<k>.tsv = romaji, reading, text, file (input of sim.exe); tx\k<k>\addy_use.bin = the usage table without fold k (everything else in it)."""
import sys, os, re, glob, subprocess, time
N = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, N)
from mkt import V, V11, U, link
sys.path.insert(0, V + r"\tools\sim")
from kana2romaji import conv
O = N + r"\tx"; FOLDS = 10
FIX = [("九/きゅう 時/", "九/く 時/"), ("四/よん 時/", "四/よ 時/"), ("四/し 時/", "四/よ 時/"), ("二/に 人/にん", "二/ふた 人/り"), ("一/いち 人/にん", "一/ひと 人/り"), ("二人/ににん", "二人/ふたり"),
       ("一/いち 週間/", "一/いっ 週間/"), ("七/なな 時/", "七/しち 時/"), ("何/なん 日/ひ ", "何/なん 日/にち "), ("何/なに 日/", "何/なん 日/"), ("後/のち ", "後/あと "), ("開い/ひらい て/て い/い", "開い/あい て/て い/い"),
       ("一/いち 回/", "一/いっ 回/"), ("一/いち 個/", "一/いっ 個/"), ("一/いち 歳/", "一/いっ 歳/"), ("八/はち 回/", "八/はっ 回/"), ("六/ろく 回/", "六/ろっ 回/"), ("十/じゅう 分/ふん", "十/じゅっ 分/ぷん"),
       ("今/こん ", "今/いま "), ("明日/あす ", "明日/あした "), ("付け/づけ て", "付け/つけ て"), ("一/いち 本/ほん", "一/いっ 本/ぽん"), ("三/さん 本/ほん", "三/さん 本/ぼん"), ("一/いち 杯/", "一/いっ 杯/"),
       ("一/いち 冊/", "一/いっ 冊/"), ("一/いち 件/", "一/いっ 件/"), ("一/いち 軒/", "一/いっ 軒/"), ("一/いち 歩/", "一/いっ 歩/"), ("一/いち 曲/", "一/いっ 曲/"), ("一/いち 階/", "一/いっ 階/"), ("一/いち 点/", "一/いっ 点/"),
       ("四/よん 人/", "四/よ 人/"), ("四/し 人/", "四/よ 人/"), ("健診/けんみ", "健診/けんしん"), ("期間中/きかんなか", "期間中/きかんちゅう"), ("今週/いましゅう", "今週/こんしゅう"), ("夜/よ ", "夜/よる ")]
HIRE = re.compile(r"(入れ\S*)/はいれ")
OKCH = re.compile(r"[\u3041-\u3096\u30a1-\u30f6\u4e00-\u9fff\u3005ー、。？！]+")


def main():
    os.makedirs(O, exist_ok=True); t0 = time.time(); rows = []
    for k in "tnuvw":
        for f in sorted(glob.glob(U + rf"\text\{k}*.txt")):
            l = [x.strip() for x in open(f, encoding="utf-8-sig")]; l = [x for x in l if x and not x.startswith("#")]
            rows += [(os.path.basename(f), i * FOLDS // len(l), x) for i, x in enumerate(l)]
    with open(O + r"\all.txt", "w", encoding="utf-8", newline="\n") as o: o.write("\n".join(r[2] for r in rows) + "\n")
    print(subprocess.run([N + r"\reader.exe", V11 + r"\dict", O + r"\all.txt", O + r"\all.tsv"], capture_output=True, text=True).stdout.strip())
    rd = [l.rstrip("\n").split("\t") for l in open(O + r"\all.tsv", encoding="utf-8")]; assert len(rd) == len(rows)
    out = [[] for _ in range(FOLDS)]; train = [[] for _ in range(FOLDS)]; drop = 0
    for (f, k, x), c in zip(rows, rd):
        for j in range(FOLDS):
            if j != k: train[j].append(x)
        if not c[1] or not OKCH.fullmatch(x): drop += 1; continue
        w = c[3]
        for a, b in FIX: w = w.replace(a, b)
        w = HIRE.sub(r"\1/いれ", w)
        r = "".join(y.rsplit("/", 1)[1] for y in w.split(" ") if y)
        if not re.fullmatch(r"[\u3041-\u3096ー、。？！]+", r): drop += 1; continue
        out[k].append(f"{conv(r)}\t{r}\t{x}\t{f}\n")
    for j in range(FOLDS):
        with open(O + rf"\f{j}.tsv", "w", encoding="utf-8", newline="\n") as o: o.writelines(out[j])
        with open(O + rf"\t{j}.txt", "w", encoding="utf-8", newline="\n") as o: o.write("\n".join(train[j]) + "\n")
    print(len(rows), "sentences,", drop, "left out,", [len(x) for x in out], f"{time.time() - t0:.0f} s")
    sets = "d2,d3,d4,d5,d6,d7,d8,d9,d10,d11,full1,full2,full3"; run = []
    for j in range(FOLDS):
        d = O + rf"\k{j}"; link(d)
        run.append(subprocess.Popen([sys.executable, "-I", "-X", "utf8", N + r"\build_use.py", d + r"\addy_use.bin", "--readings", U + r"\rare_readings.tsv", "--sets", sets, "--text", O + rf"\t{j}.txt"], creationflags=0x4000, stdout=subprocess.DEVNULL))
    print("tables", [p.wait() for p in run], f"{time.time() - t0:.0f} s")


if __name__ == "__main__": main()
