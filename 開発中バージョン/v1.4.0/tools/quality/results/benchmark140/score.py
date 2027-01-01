from pathlib import Path as P
import sys, csv, random, json,collections
up=P(sys.argv[1]).resolve()
sys.path.insert(0,str(up/'tools'))
import bench as b
sets=b.load_sets('dev')
labels=b.load_labels('dev')
names=['jaA','jaB','jaC','postsja']
pairs=set()
results={}
msdir=up/'results/20261212-081920-real'
import hashlib
for entry in (msdir/'manifest.sha256').read_text('utf8').splitlines():
 sha,file=entry.split('  ',1)
 if file=='meta.json' or file in [f'out/real.msime__c3_{k}.tsv' for k in names]:
  assert b.same_bytes(msdir/file,sha)
paths={'msime':up/'results/20261212-081920-real/out/real.msime'}
for f in ('addy',):
 if P(f+'__c3_jaA.tsv').exists():paths[f]=P(f)
extra=P('extra.tsv')
if extra.exists():
 for a,c,label in b.rows_of(extra):
  assert (a,c) not in labels and label in b.LABELS
  labels[a,c]=label
records={}
for name,base in paths.items():
 allrows={}
 for k in names:
  rows=sets['c3_'+k]['rows']
  text={(a,i):s for a,i,s in b.rows_of(P(str(base)+'__c3_'+k+'.tsv'))}
  assert len(text)==len(rows)
  verify,_=b.score_sentences(rows,text,labels)
  assert verify["missing"]==0 and verify["pending"]==0
  for r in rows:
   got=text[r['source'],r['id']]
   verdict=b.verdict(r,got,labels)
   if verdict=='?':pairs.add((b.norm(r['meant']),b.drop_auto_closers(got,r['meant'])))
   ident=(k,r['id'])
   records.setdefault(ident,[k,r['id'],r['keys'],r['meant']]).extend([got,verdict])
   allrows[ident]=verdict
  assert verify["fair"]==sum(v in ('exact','A') for (t,i),v in allrows.items() if t==k)
 assert len(allrows)==1099
 result={}
 for group,ks in [(k,[k]) for k in names]+[('AB',names[:2]),('ordinary',['jaA','jaB','postsja']),('total',names)]:
  vs=collections.Counter(v for (k,i),v in allrows.items() if k in ks)
  n=sum(vs.values()); good=vs['exact']+vs['A']
  result[group]=dict(n=n,good=good,percent=100*good/n,counts=dict(vs))
  print(name,group,n,good,round(100*good/n,3),dict(vs))
 results[name]=result
if pairs:
 pairs=sorted(pairs)
 random.Random(140).shuffle(pairs)
 print('unrated',len(pairs))
 P('review.tsv').write_text(''.join(f'{i}\t{a}\t{c}\n' for i,(a,c) in enumerate(pairs,1)),encoding='utf8',newline='\n')
else:
 P('stats.json').write_text(json.dumps(results,indent=2),encoding='utf8')
 with P('details.tsv').open('w',encoding='utf-8-sig',newline='') as f:
  w=csv.writer(f,delimiter='\t',lineterminator='\n')
  w.writerow(['区分','ID','入力','正解']+[h for name in paths for h in (name,name+' 判定')])
  w.writerows(records.values())

