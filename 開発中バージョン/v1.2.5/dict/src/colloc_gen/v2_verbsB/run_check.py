"""Run build_v121_colloc.py check over every colloc_v121_*.tsv and summarise what concerns verbs_40..51."""
import glob
import os
import re
import subprocess
import sys

SRC = r"D:\自作ソフト\Addy IME\開発中バージョン\v1.2.1\dict\src"
HERE = os.path.dirname(os.path.abspath(__file__))
MINE = re.compile(r"verbs_(4\d|5[01])\.tsv")
files = sorted(glob.glob(os.path.join(SRC, "colloc_v121_*.tsv")))
r = subprocess.run([sys.executable, "-I", "-X", "utf8", os.path.join(SRC, "build_v121_colloc.py"), "check"] + files,
                   capture_output=True, text=True, encoding="utf-8")
lines = r.stdout.splitlines()
with open(os.path.join(HERE, "check_out.txt"), "w", encoding="utf-8") as f:
    f.write(r.stdout + "\n" + r.stderr)
err = [x for x in lines if x.startswith("ERROR")]
err_mine = [x for x in err if MINE.search(x)]
warn_mine = [x for x in lines if x.startswith("WARN") and MINE.search(x)]
spell = sorted({x.split(": ", 1)[1] for x in warn_mine if "is not a dictionary spelling" in x})
pref = sorted({x.split(": ", 1)[1] for x in warn_mine if "no dictionary word" in x})
print("files checked:", len(files), "exit", r.returncode)
print("errors total:", len(err), " involving my files:", len(err_mine))
for x in err_mine[:40]:
    print(x)
print("my warnings:", len(warn_mine), " unique noun-spelling:", len(spell), " unique prefix:", len(pref))
print("--- noun spelling")
print("\n".join(spell))
print("--- prefix (compact)")
print(" | ".join(re.sub(r"no dictionary word reading '(.+?)…' is spelled '(.+?)…'", r"\1:\2", x) for x in pref))
print("--- summary:", lines[-1] if lines else r.stderr[-300:])
