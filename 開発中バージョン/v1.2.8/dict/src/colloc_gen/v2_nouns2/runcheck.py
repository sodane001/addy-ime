"""Run the official checker (check only) on every colloc_v121_*.tsv and summarise what concerns nouns_12..22."""
import glob
import os
import re
import subprocess
import sys

SRC = "D:\\自作ソフト\\Addy IME\\開発中バージョン\\v1.2.1\\dict\\src"
HERE = os.path.dirname(os.path.abspath(__file__))
files = sorted(glob.glob(os.path.join(SRC, "colloc_v121_*.tsv")))
r = subprocess.run([sys.executable, "-I", "-X", "utf8", os.path.join(SRC, "build_v121_colloc.py"), "check"] + files,
                   capture_output=True, text=True, encoding="utf-8")
out = r.stdout.splitlines()
with open(os.path.join(HERE, "check_out.txt"), "w", encoding="utf-8") as f:
    f.write(r.stdout + "\n--- stderr ---\n" + r.stderr)
mine = re.compile(r"colloc_v121_nouns_(1[2-9]|2[0-2])\.tsv")
errs = [l for l in out if l.startswith("ERROR")]
my_errs = [l for l in errs if mine.search(l)]
my_warn = [l for l in out if not l.startswith("ERROR") and mine.search(l)]
as_warn = [l for l in my_warn if "is not a dictionary spelling" in l]
br_warn = [l for l in my_warn if "no dictionary word reading" in l]
print("files checked:", len(files), "exit", r.returncode)
print("errors total:", len(errs), " involving my files:", len(my_errs))
for l in my_errs[:60]:
    print("  ", l)
print("my warnings:", len(my_warn), " As:", len(as_warn), " Br:", len(br_warn))
show = "-v" in sys.argv
for l in as_warn if show else []:
    print("  ", l)
# Br warnings whose Bs has no kana are nouns: those are worth a look
for l in br_warn if show else []:
    m = re.search(r"is spelled '(.+?)…'", l)
    if m and not any("ぁ" <= c <= "ゖ" for c in m.group(1)):
        print("  ", l)
print("last lines:")
for l in out[-3:]:
    print("  ", l)
if r.stderr.strip():
    print("stderr:", r.stderr.strip()[:500])
