"""How many words of a list a set of text files uses. usage: python -I -X utf8 check_words.py <words.txt> <file> [<file> ...]"""
import re, sys
words = [l.rstrip("\n").split("\t") for l in open(sys.argv[1], encoding="utf-8") if l.strip() and not l.startswith("#")]
text = [l.strip() for f in sys.argv[2:] for l in open(f, encoding="utf-8") if l.strip() and not l.startswith("#")]
one = two = 0
for w in words:
    s = w[1]
    if re.search(r"[ぁ-ん]$", s) and len(s) > 1: s = s[:-1]  # verbs and adjectives: without the ending
    n = sum(s in t for t in text)
    one += n >= 1; two += n >= 2
print(f"lines={len(text)} words in the list={len(words)} used once or more={one} twice or more={two}")