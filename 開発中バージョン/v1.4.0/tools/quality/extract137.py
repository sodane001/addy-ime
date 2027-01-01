"""Collect candidate relationships in development sentences only.

The input list is determined before scores are read. Exclude any readings
that coincide with existing independent evaluations (no access to labels).
"""
from pathlib import Path
import argparse
import concurrent.futures
import hashlib
import json
import os
import subprocess
import sys

HERE=Path(__file__).resolve().parent
sys.path.insert(0,str(HERE))
from compare import SETS,get_rows,ROOT


def rows(suite,work):
    return (x for key in SETS[suite] for x in get_rows(key,work))


def collect(work):
    def digest(r):
        return hashlib.sha256(r.encode()).digest()
    excluded={digest(r[1]) for k in ('check','test','h6test','independent','contrast','examples',
                'shortblind','shortchallenge','blind136','senses136') for r in rows(k,work)}
    seen=set()
    for k in ('dev','h6dev','daily','legacy'):
        n=skip=0
        for row in rows(k,work):
            key=digest(row[1])
            if k in ('daily','legacy') and key[0]>=80: continue
            if key in seen or key in excluded:
                skip+=1
                continue
            seen.add(key)
            n+=1
            yield [k,row[1],row[2],key[1]%5]
        print(k,'development',n,'overlap',skip,flush=True)


def extract(opt):
    env=dict(os.environ,ADDY_TUNE='')
    folder=opt.work/'spans'
    folder.mkdir(parents=True,exist_ok=True)
    if opt.score:
        jobs=len(list(folder.glob('probe_*.in')))
        if not jobs:raise ValueError('run the development probe first')
    else:
        data=list(collect(opt.work))
        jobs=opt.jobs
        (folder/'data.json').write_text(json.dumps(data,ensure_ascii=False),encoding='utf-8')
    def run(i):
        src=folder/f'probe_{i}.in'
        dst=src.with_suffix('.tsv')
        if opt.score:
            cmd=[opt.exe,'--score',opt.score,dst,folder/f'{opt.label}_{i}.tsv']
        else:
            src.write_text(''.join(f'{j}\t{data[j][1]}\t-\n' for j in range(i,len(data),jobs)),
                           encoding='utf-8',newline='\n')
            cmd=[opt.exe,opt.dictionary,src,dst]
        subprocess.run(cmd,env=env,check=True,creationflags=0x8000000)
        print('completed',i,flush=True)
    with concurrent.futures.ThreadPoolExecutor(opt.jobs) as pool:
        list(pool.map(run,range(jobs)))


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('exe',type=Path)
    p.add_argument('--work',type=Path,default=ROOT/'build/lab')
    p.add_argument('--dictionary',type=Path,default=ROOT/'dict')
    p.add_argument('--score',type=Path)
    p.add_argument('--label',default='span')
    p.add_argument('--jobs',type=int,default=4)
    extract(p.parse_args())
