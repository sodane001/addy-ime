import glob
import os
import re
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
SRC = r"D:\自作ソフト\Addy IME\開発中バージョン\v1.2.1\dict\src"
py = sys.executable
r = subprocess.run([py, "-I", "-X", "utf8", os.path.join(HERE, "gen.py"), SRC], capture_output=True, text=True, encoding="utf-8")
print("gen:", r.stdout.strip(), r.stderr.strip()[-2000:])
files = sorted(glob.glob(os.path.join(SRC, "colloc_v121_verbs_*.tsv")), key=lambda p: int(re.search(r"_(\d+)\.tsv$", p).group(1)))
r = subprocess.run([py, "-I", "-X", "utf8", os.path.join(SRC, "build_v121_colloc.py"), "check"] + files,
                   capture_output=True, text=True, encoding="utf-8")
with open(os.path.join(HERE, "check.txt"), "w", encoding="utf-8") as f:
    f.write(r.stdout)
if r.stderr.strip():
    print("checker stderr:", r.stderr.strip()[-2000:])
r = subprocess.run([py, "-I", "-X", "utf8", os.path.join(HERE, "summ.py"), SRC], capture_output=True, text=True, encoding="utf-8")
print("summ:", r.stdout.strip().encode("ascii", "replace").decode(), r.stderr.strip()[-2000:])
