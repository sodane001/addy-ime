"""Candidate learning and held-out checks for phrase-by-phrase conversion.

Use the reference statistical dictionary to find clause boundaries. A new
conversion starts after one or more correctly committed clauses. Do not
repair reverse readings or use observed conversion results to choose cases.
"""
from pathlib import Path
from concurrent.futures import ThreadPoolExecutor
import argparse
import collections
import hashlib
import json
import os
import re
import subprocess
import sys

HERE=Path(__file__).resolve().parent
sys.path.insert(0,str(HERE))
from compare import ROOT,SETS,get_rows,norm

KANA=re.compile('[ぁ-ゖー]+')
SEPARATOR='\x1f'
REF=ROOT.parent/'v1.3.7'
DATA_ID='44628441f52b68f032802366a1f0c682243ef753ef3e340020182df48de3a528'


def compile_exe(src,core,out,defines=(),more=()):
    args=['x86_64-w64-mingw32-g++','-std=c++17','-O3','-DUNICODE','-D_UNICODE','-municode','-static',
          *defines,'-I',core,'-I',ROOT/'tools',*more,src,'-o',out,
          '-lole32','-loleaut32','-luuid','-luser32','-ladvapi32','-lshell32']
    subprocess.run(args,check=True,creationflags=0x08000000)


def build(dst):
    core=REF/'src/ime_core'
    tmp=dst/'probe_headers'
    tmp.mkdir(parents=True,exist_ok=True)
    header=(core/'Dictionary.h').read_text(encoding='utf8')
    # This enables observation of left-context candidates only in this probe.
    # The original scoring with/without committed context is unchanged.
    guard='_clausePos134>=_clauseList.size() || !_shortText135.empty() || !UseLeft().empty() ||'
    if header.count(guard)!=1:raise ValueError('unexpected reference header')
    (tmp/'Dictionary.h').write_text(header.replace(guard,guard.replace(' || !UseLeft().empty()','')),
                                    encoding='utf8',newline='\n')
    compile_exe(HERE.parent/'clause/units.cpp',core,dst/'units.exe')
    compile_exe(HERE/'probe138.cpp',tmp,dst/'probe_left.exe',more=('-I',core))
    print('built units and observation tools',flush=True)


def split(rows,dst,exe):
    src=dst/'source.tsv'
    units=dst/'units.txt'
    src.write_text(''.join(f'{i}\t{r[1]}\t{r[2]}\n' for i,r in enumerate(rows)),encoding='utf8',newline='\n')
    subprocess.run([exe,REF/'dict',src,units],check=True,creationflags=0x08000000)
    pieces=[]
    for source,line in zip(rows,units.open(encoding='utf8'),strict=True):
        segments=[]
        for seg in line.rstrip('\n').split('\t'):
            fields=seg.split('|')
            if len(fields)>=2:segments.append(tuple(fields[:2]))
        if len(segments)<2:continue
        read,words=zip(*segments)
        if ''.join(read)!=source[1] or ''.join(words) not in source[2].split(' || '):
            raise ValueError('reference segmentation mismatch')
        for i in range(1,len(segments)):
            kana,text=read[i],words[i]
            while kana and text and kana[-1]==text[-1] and not KANA.fullmatch(kana[-1]):
                kana,text=kana[:-1],text[:-1]
            if len(kana)<2 or not text or not KANA.fullmatch(kana):continue
            prefix=SEPARATOR.join(words[:i])
            prefix_kana=SEPARATOR.join(read[:i])
            pieces.append([source[0],kana,text,source[3],words[i-1],prefix,prefix_kana])
    print('clauses after earlier commits',len(pieces),collections.Counter(q[0] for q in pieces),flush=True)
    return pieces


def generate(opt):
    dest=opt.dest.resolve()
    dest.mkdir(parents=True,exist_ok=True)
    if opt.build:build(dest)
    if opt.suite:
        rows=[[s,r[1],r[2],-1] for s in opt.suite.split(',') for k in SETS[s] for r in get_rows(k,opt.work)]
    else:
        data=(opt.choices/'data.json').read_bytes()
        if hashlib.sha256(data).hexdigest()!=DATA_ID:raise ValueError('unexpected development data')
        rows=json.loads(data)
    units=opt.units or dest/'units.exe'
    data=split(rows,dest,units)
    def history(q):
        if not opt.text_only:return q[4:]
        # The older protocol can supply the committed surface only.
        # Preserve all previous pieces but do not synthesize readings.
        left=q[5].replace(SEPARATOR,'')
        return [left,left,'']
    if opt.suite:
        src=dest/'input.tsv'
        src.write_text(''.join('\t'.join([q[1],q[2],*history(q)])+'\n' for q in data),encoding='utf8',newline='\n')
        print('held-out input SHA-256',hashlib.sha256(src.read_bytes()).hexdigest())
        return
    kept=[]
    seen=set()
    for q in data:
        # Avoid both training twice and splitting identical preceding pieces.
        key=tuple(q[4:]+[q[1]])
        if key in seen:continue
        seen.add(key)
        kept.append(q)
    part=json.dumps([q[:4] for q in kept],ensure_ascii=False,separators=(',',':')).encode('utf8')
    (dest/'data.json').write_bytes(part)
    print('training rows',len(kept),'sha256',hashlib.sha256(part).hexdigest(),flush=True)
    def worker(k):
        src=dest/f'probe{k}.in'
        out=dest/f'probe{k}.tsv'
        src.write_text(''.join('\t'.join([str(i),kept[i][1],*history(kept[i])])+'\n'
                               for i in range(k,len(kept),8)),encoding='utf8',newline='\n')
        subprocess.run([dest/'probe_left.exe',REF/'dict',src,out],check=True,creationflags=0x08000000)
        print('finished',k,out.stat().st_size,flush=True)
    with ThreadPoolExecutor(opt.jobs) as pool:list(pool.map(worker,range(8)))


def evaluate(opt):
    root=opt.dest.resolve()
    source=root/'input.tsv'
    args=[opt.sim.resolve(),opt.dictionary.resolve(),source,root/f'{opt.tag}.out','0']
    if opt.cut:args.append('cut')
    env=dict(os.environ,ADDY_TUNE=opt.tune)
    env.pop('CTX_LAST',None)
    subprocess.run(args,env=env,check=True,creationflags=0x08000000)
    totals=collections.Counter()
    def stream(tag):
        with (root/f'{tag}.out').open(encoding='utf8') as f:
            for line in f:
                first,n,rest=line.rstrip('\n').split('\t')
                if int(n)<1 or (rest and (int(n)!=1 or first!=rest.split('|')[0])):
                    raise ValueError('invalid clause alignment')
                yield [norm(k) for k in rest.split('|')] if rest else [norm(first)]
    for i,(line,a,b) in enumerate(zip(source.open(encoding='utf8'),stream(opt.base or opt.tag),
                                    stream(opt.tag),strict=True)):
        y=norm(line.split('\t')[1])
        if not a[0] or not b[0]:raise ValueError('empty candidate')
        totals.update(n=1,improved=a[0]!=y and b[0]==y,regressed=a[0]==y and b[0]!=y,
                      changed=a[0]!=b[0])
        for k in (1,3,5,9):
            totals[f'old{k}']+=y in a[:k]
            totals[f'new{k}']+=y in b[:k]
    print(opt.tag,dict(totals))
    if opt.out:
        if not opt.base:raise ValueError('a paired report needs a baseline')
        meta={'old':'1.3.7','current':'1.3.8','ms':0,'cut':opt.cut,
              'surface_only':opt.text_only,'input_sha256':hashlib.sha256(source.read_bytes()).hexdigest(),
              'scores':dict(totals)}
        opt.out.parent.mkdir(parents=True,exist_ok=True)
        opt.out.write_text(json.dumps(meta,indent=2)+'\n',encoding='utf8',newline='\n')


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('dest',type=Path)
    p.add_argument('--choices',type=Path)
    p.add_argument('--units',type=Path)
    p.add_argument('--suite')
    p.add_argument('--work',type=Path,default=ROOT/'build/lab')
    p.add_argument('--build',action='store_true')
    p.add_argument('--text-only',action='store_true',help='committed text without reading annotations')
    p.add_argument('--jobs',type=int,default=3)
    p.add_argument('--sim',type=Path)
    p.add_argument('--dictionary',type=Path,default=ROOT/'dict')
    p.add_argument('--base')
    p.add_argument('--tag')
    p.add_argument('--cut',action='store_true')
    p.add_argument('--tune',default='')
    p.add_argument('--out',type=Path,help='write paired aggregate scores as JSON')
    args=p.parse_args()
    if args.sim:evaluate(args)
    else:generate(args)
