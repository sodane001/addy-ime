"""Extract candidate pairs from a fixed subset of development inputs.

Only the reading is sent to the isolated native replay. Gold alternatives are
joined afterwards. No new blind set or output from a held-out replay is used.
"""
from pathlib import Path
from concurrent.futures import ThreadPoolExecutor
import argparse
import hashlib
import json
import os
import re
import subprocess
import sys

HERE=Path(__file__).resolve().parent
sys.path.insert(0,str(HERE))
from compare import SETS,get_rows,ROOT


def rows(suite,work):
    return (r for k in SETS[suite] for r in get_rows(k,work))


def digest(reading):
    return hashlib.sha256(reading.encode('utf8')).digest()


def selected(work):
    # Collect only the reading hashes needed to reject cross-split overlap.
    excluded={digest(r[1]) for k in ('check','test','h6test','independent','contrast','examples',
                  'shortblind','shortchallenge','blind136','senses136','short137','long137')
                  for r in rows(k,work)}
    seen=set()
    for suite in ('dev','h6dev','daily','legacy'):
        n=0
        for row in rows(suite,work):
            key=digest(row[1])
            if suite in ('daily','legacy') and key[0]>=96:continue
            if key in seen or key in excluded:continue
            seen.add(key)
            n+=1
            yield suite,row[1],row[2],int.from_bytes(key[1:5],'little')%5
        print(suite,n,flush=True)


def extra(path, work):
    """A stable subset of unambiguous readings from the original training pool.

    This source already occurs in context-model training. Use it only for
    fitting, with a lower weight. Never report it as validation data.
    """
    with path.open('rb') as f:
        if hashlib.file_digest(f,'sha256').hexdigest()!='2f821ee5e2a3d9ca9d52c74ed703fdad3c24395f8e350770b9514b84d575c25b':
            raise ValueError('unexpected training file')
    exclude={digest(r[1]) for k in ('check','test','dev','daily','legacy','h6dev','h6test',
                'independent','contrast','examples','shortblind','shortchallenge','blind136',
                'senses136','short137','long137','chatdev137','neutral137','suffixdev137')
                for r in rows(k,work)}
    kana=re.compile('[ぁ-ゖー]{8,42}')
    written=re.compile('[ぁ-ゖァ-ヺー一-鿿々]{6,38}')
    found={}
    with path.open(encoding='utf8') as f:
        for line in f:
            text,read,*_=line.split('\t',2)
            if not kana.fullmatch(read) or not written.fullmatch(text) or read==text:continue
            key=digest(read)
            if key[0]>=28 or key in exclude:continue
            if read not in found:found[read]=text
            elif found[read]!=text:found[read]=None
    for read,text in found.items():
        if text:yield 'corpus',read,text,-1


def extract(opt):
    data=list(extra(opt.corpus,opt.work) if opt.corpus else selected(opt.work))
    dst=opt.dest
    dst.mkdir(parents=True,exist_ok=True)
    table=json.dumps(data,ensure_ascii=False,separators=(',',':')).encode('utf8')
    (dst/'data.json').write_bytes(table)
    print('rows',len(data),'sha256',hashlib.sha256(table).hexdigest(),flush=True)
    # Fixed shards make the output order independent of the number of workers.
    def worker(i):
        src=dst/f'probe{i}.in'
        out=dst/f'probe{i}.tsv'
        src.write_text(''.join(f'{j}\t{data[j][1]}\n' for j in range(i,len(data),8)),
                       encoding='utf8',newline='\n')
        subprocess.run([opt.exe.resolve(),opt.dictionary.resolve(),src,out],
                       check=True,creationflags=0x08000000,env=dict(os.environ,ADDY_TUNE=''))
        print('finished',i,out.stat().st_size,flush=True)
    with ThreadPoolExecutor(opt.jobs) as pool:
        list(pool.map(worker,range(8)))


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('exe',type=Path)
    p.add_argument('dest',type=Path)
    p.add_argument('--work',type=Path,default=ROOT/'build/lab')
    p.add_argument('--dictionary',type=Path,default=ROOT.parent/'v1.3.7/dict')
    p.add_argument('--jobs',type=int,default=4)
    p.add_argument('--corpus',type=Path,help='optional additional training pool (reads.tsv)')
    extract(p.parse_args())
