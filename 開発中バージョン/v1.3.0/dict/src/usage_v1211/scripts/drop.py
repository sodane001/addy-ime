r"""drop.py <folder> : leaves out the lines that are about spellings or are not wanted in a usage text"""
import sys, glob, re
P = re.compile("性交|お問い合わせとお問合せ|割り振りか割振り|書初めと書き初め|すべてと全てが|幾許もないと書く|宛もとは書かない|お寿司、お鮨"); n = 0
for f in glob.glob(sys.argv[1] + r"\*.txt"):
    L = open(f, encoding="utf-8").read().split("\n"); K = [l for l in L if l.startswith("#") or not P.search(l)]
    if len(K) != len(L): n += len(L) - len(K); open(f, "w", encoding="utf-8", newline="\n").write("\n".join(K))
print(n, "lines left out")
