"""Supplementary external accuracy checks for two frozen engines.

Only the kana and the supplied committed surface reach the engine. This
test has no access to the reading of that surface. It never reconstructs
one from an answer. Each test is a fresh input into an isolated profile.
No prompts, benchmarks or reference answers are included in the product.
"""
from pathlib import Path
from collections import Counter
import argparse
import hashlib
import json
import os
import statistics
import subprocess
import tempfile
import unicodedata
import urllib.request

ROOT=Path(__file__).resolve().parents[2]
AJIMEE='azooKey/AJIMEE-Bench/401666cd56d1a570c2021798b64b6da4396bfd45/JWTD_v2/v1/'
HARD='fangquinlan/KanaKanji-HardBench/efc8e5e6497c5e28f151a8373b0fe5944432ee91/data/'
FILES={
    'evaluation_items.json':(AJIMEE,'e9eb668fd6aa14b1e26436f429b5550108af0a1dfd443b8cea0bcb3ab3028fca'),
    'questions.jsonl':(HARD,'d1a16c3584ba5d5ddebd95f6f86070b59dcc51457983fe47445de92ef579ed48'),
    'answer_key.jsonl':(HARD,'ef313e41f3911b2f250b5c1051400739a6ca8c7e4d759169f63ad6cb8d6a1abc')
}


def read(folder,name,download):
    path=folder/name
    prefix,digest=FILES[name]
    if not path.exists() and download:
        url='https://raw.githubusercontent.com/'+prefix+name
        with urllib.request.urlopen(url,timeout=30) as source:
            raw=source.read(512*1024)
        if hashlib.sha256(raw).hexdigest()!=digest:raise ValueError('unexpected download '+name)
        path.parent.mkdir(parents=True,exist_ok=True)
        path.write_bytes(raw)
    raw=path.read_bytes()
    if hashlib.sha256(raw).hexdigest()!=digest:raise ValueError('unexpected input '+name)
    if name.endswith('.json'):return json.loads(raw)
    return [json.loads(s) for s in raw.splitlines()]


def items(a):
    ajimee=read(a.inputs,'evaluation_items.json',a.fetch)
    hard=read(a.inputs,'questions.jsonl',a.fetch)
    answers={r['id']:r['accepted_outputs'] for r in read(a.inputs,'answer_key.jsonl',a.fetch)}
    assert len(ajimee)==200 and len(answers)==len(hard)==400
    for r in ajimee:
        label='AJIMEE-context' if r['context_text'] else 'AJIMEE-plain'
        yield label,r['context_text'],r['input'],r['expected_output']
    for r in hard:
        assert not r['suffix_text']
        yield 'HardBench',r['context_text'],r['input'],answers[r['id']]


def hira(s):
    return ''.join(chr(ord(c)-0x60) if 'ァ'<=c<='ヶ' else c for c in s)


def replay(probe,dictionary,items,ms):
    # The clause simulator's second column is reserved for a reference in
    # older tests. Leave it empty. With no reading provided, the protocol
    # supplies the preceding text as one unannotated surface.
    lines=[]
    for name,context,reading,_ in items:
        assert reading and not set(context+reading).intersection('\n\r\t\x1f')
        lines.append(hira(reading)+'\t\t'+context+'\n')
    with tempfile.TemporaryDirectory(prefix='AddyPublic-') as d:
        src,dst=Path(d)/'input.tsv',Path(d)/'output.tsv'
        src.write_text(''.join(lines),encoding='utf8',newline='\n')
        env=dict(os.environ,ADDY_TUNE='')
        for k in ('CTX_FULL','CTX_LAST'):env.pop(k,None)
        subprocess.run([probe.resolve(),dictionary.resolve(),src,dst,str(ms)],env=env,
                       creationflags=0x08000000,check=True)
        got=[line.split('\t')[0] for line in dst.read_text(encoding='utf8').splitlines()]
    if len(got)!=len(items) or not all(got):raise ValueError('missing predictions')
    return got


def distance(a,b):
    prev=list(range(len(b)+1))
    for i,x in enumerate(a,1):
        cur=[i]
        for j,y in enumerate(b,1):
            cur.append(min(prev[j]+1,cur[-1]+1,prev[j-1]+(x!=y)))
        prev=cur
    return prev[-1]


def evaluate(a):
    cases=list(items(a))
    print('counts',dict(Counter(q[0] for q in cases)))
    if not a.ref and not a.current:return
    if not a.ref or not a.current or not a.out:raise ValueError('specify both probes and output JSON')
    old=replay(a.ref,a.old_dict,cases,a.ms)
    new=replay(a.current,a.dictionary,cases,a.ms)
    result={}
    for name in ('AJIMEE-plain','AJIMEE-context','HardBench'):
        convert=(lambda s:unicodedata.normalize('NFC',s)) if name=='HardBench' else (lambda s:s)
        scores=Counter()
        before,after=[],[]
        for (suite,_,_,expected),x,y in zip(cases,old,new,strict=True):
            if name!=suite:continue
            x,y=convert(x),convert(y)
            valid={convert(s) for s in expected}
            assert valid and all(valid)
            p,q=x in valid,y in valid
            scores.update(n=1,prev=p,now=q,improved=q and not p,regressed=p and not q,changed=x!=y)
            before.append(min(distance(x,s)/len(s) for s in valid))
            after.append(min(distance(y,s)/len(s) for s in valid))
        assert scores['n']==(400 if name=='HardBench' else 100)
        result[name]=dict(scores,mean_min_cer_previous=statistics.mean(before),mean_min_cer=statistics.mean(after))
        print(name,result[name])
    report={'old':'1.3.7','current':'1.3.8','ms':a.ms,
            'sources':{name:{'url':'https://raw.githubusercontent.com/'+src+name,'sha256':digest}
                       for name,(src,digest) in FILES.items()},'scores':result}
    a.out.parent.mkdir(parents=True,exist_ok=True)
    a.out.write_text(json.dumps(report,indent=2,ensure_ascii=False)+'\n',encoding='utf8',newline='\n')


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('inputs',type=Path)
    p.add_argument('--fetch',action='store_true',help='download pinned public JSON if missing')
    p.add_argument('--ref',type=Path)
    p.add_argument('--current',type=Path)
    p.add_argument('--old-dict',type=Path,default=ROOT.parent/'v1.3.7/dict')
    p.add_argument('--dictionary',type=Path,default=ROOT/'dict')
    p.add_argument('--ms',type=int,choices=(0,1),default=0)
    p.add_argument('--out',type=Path)
    evaluate(p.parse_args())
