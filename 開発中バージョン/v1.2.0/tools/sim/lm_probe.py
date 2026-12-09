import sys
sys.path.insert(0, r'D:\自作ソフト\Addy IME\開発中バージョン\v1.2.0-pre.13\dict\src')
from build_v120pre13_lm import read_lm
path, words_file, out_file = sys.argv[1], sys.argv[2], sys.argv[3]
uni, bi = read_lm(path)
bir = {}
for k, v in bi.items():
    l, r = k.split('\t', 1)
    bir.setdefault(r, []).append((l, v[0], v[1]))
words = [w.strip().lstrip('\ufeff') for w in open(words_file, encoding='utf-8') if w.strip()]
with open(out_file, 'w', encoding='utf-8') as f:
    for w in words:
        f.write(f'{w}\tUNI={uni.get(w)}\tBI={bir.get(w, [])[:15]}\n')
