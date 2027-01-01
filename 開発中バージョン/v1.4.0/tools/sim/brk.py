import sys
sys.path.insert(0,".")
from score import norm
sets=[("d2","input5.tsv",""),("d3","input7.tsv",""),("d4","input9.tsv",""),("d5","input11.tsv",""),("full1","input.tsv","holdout,holdout2,holdout3"),("full2","input2.tsv","holdout4"),("full3","input3.tsv","holdout5")]
for mode in ("","ms"):
  for n,f,h in sets:
    hold=set(h.split(",")) if h else set()
    cats=[l.rstrip("\n").split("\t")[3] for l in open(f,encoding="utf-8") if l.strip()]
    a=[l.rstrip("\n").split("\t") for l in open(f"out_ev_b0{mode}_{n}.tsv",encoding="utf-8") if l.strip()]
    try: b=[l.rstrip("\n").split("\t") for l in open(f"out_ev_{sys.argv[1]}{mode}_{n}.tsv",encoding="utf-8") if l.strip()]
    except FileNotFoundError: continue
    for c,x,y in zip(cats,a,b):
      if c in hold: continue
      alts=[norm(e) for e in x[2].split(" || ")]
      if norm(x[3]) in alts and norm(y[3]) not in alts:
        print(f"BRK{mode} {n}: {x[2].split(' || ')[0]}  =>  {y[3]}")
