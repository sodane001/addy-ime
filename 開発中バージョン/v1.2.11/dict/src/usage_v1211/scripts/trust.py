r"""trust.py <folder with ev.pkl of evs.py> <RuleTrust.inc> : fits the weights of RuleTrust.h (three regressions: PolishTopCandidate, nouns, verbs)"""
import sys, subprocess, re, os
N = os.path.dirname(os.path.abspath(__file__)); F, OUT = sys.argv[1:3]
rows = []
FEATS = "one,ps,ctx,own,mod,mod3,unr,od,odn,odu"
G = [("polish", [("polish0", "Other"), ("polish1", "Second"), ("polish2", "First"), ("polish3", "Star"), ("polish4", "Weak"), ("polish5", "Net")]), ("homo", [("homo", "Homo")]), ("noun1210", [("noun1210", "Noun")]),
     ("v1", [("v128b", "Verb128"), ("v129", "Verb129"), ("v1210", "Verb1210")])]
for p, kinds in G:
    r = subprocess.run([sys.executable, "-X", "utf8", N + r"\lr2.py", F, p, "--feats", FEATS], stdout=subprocess.PIPE, encoding="utf-8").stdout
    print(p, "|", " | ".join(r.strip().split("\n")[:3])); w = eval(re.search(r"weights (\{.*\})", r).group(1))
    for ps, name in kinds:
        v = [w.get("one", 0) + w.get("ps:" + ps, 0)] + [w.get(k, 0) for k in ("ctx", "own", "mod", "mod3", "unr", "od", "odn", "odu")]
        rows.append("        {" + ", ".join(f"{x:.2f}" for x in v) + "}, // " + name + "\n")
open(OUT, "w", encoding="utf-8", newline="\n").writelines(rows); print("".join(rows))
