from pathlib import Path as P
import sys,tempfile,hashlib,json
up,root=P(sys.argv[1]).resolve(),P(sys.argv[2]).resolve()
sys.path.insert(0,str(root/'tools/input'))
from live138 import replay
keys=['jaA','jaB','jaC','postsja']
rows=[r.split('\t') for k in keys for r in (up/f'sets/c3_{k}.tsv').read_text('utf-8-sig').splitlines()]
assert len(rows)==1099
assert all(set(r[2])<=set('abcdefghijklmnopqrstuvwxyz.,!?-') for r in rows)
with tempfile.TemporaryDirectory() as w:
 d=P(w)
 path=d/'keys.tsv'
 path.write_text(''.join(r[2]+'\t\n' for r in rows),encoding='utf8',newline='\n')
 replayed=replay(root,'addy140',path,d,keys=True,ms=0)
 assert len(replayed)==len(rows)
 for i,r in enumerate(replayed,1):
  assert r[0]==str(i) and len(r) in (8,10) and r[1]
 for name in keys:
  out=P(f'addy__c3_{name}.tsv')
  out.write_text(''.join(f'{r[0]}\t{r[1]}\t{a[1]}\n' for r,a in zip(rows,replayed) if r[0]==name),encoding='utf8',newline='\n')
  print(out,hashlib.sha256(out.read_bytes()).hexdigest())
 print('preview same as space:',sum(r[1]==r[3] for r in replayed))

