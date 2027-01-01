"""Compare the top preview and a fresh clause conversion in the text service.

Use kana typed with the supplied romaji converter. Trigger its preview once, at
the end of input. Compare v1.3.8 with v1.4.0, including a final n instead of nn.
For real key handling (Space can also cycle candidates), see dispatch138.py.
No keystrokes are sent to Windows. The mock context does not display a window.
"""
import argparse
import collections
from concurrent.futures import ThreadPoolExecutor
import hashlib
import json
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
import uuid

HERE = Path(__file__).resolve().parent
sys.path[:0] = [str(HERE), str(HERE.parent/'quality')]
from input import compiler, isolate_headers
from compare import SETS, get_rows, ROOT, right

LAB = ROOT / 'build/lab'


def replay(root, tag, source, out_folder, *, commits=False, keys=False, editor=False, ms=0, verify_server=False):
    if (sum([commits, keys, editor]) > 1 or ((ms or verify_server) and not (keys or editor))
            or (ms and verify_server)):
        raise ValueError('incompatible replay modes')
    private = out_folder / tag
    private.mkdir()
    src, run, data = (private / name for name in ['src', 'run', 'data'])
    run.mkdir()
    data.mkdir()
    edit = isolate_headers(root / 'src/ime_core', src, 'AddyIME_Test_' + uuid.uuid4().hex)
    edit('TextService.h', ('\nprivate:\n', '\npublic:\n'))
    edit('Settings.h', ('bool enableLearning = true;', 'bool enableLearning = false;'))
    if not ms:
        edit('Settings.h', ('bool useMsImeFallback = true;', 'bool useMsImeFallback = false;'))
    exe = run / 'live.exe'
    driver = 'editor138.cpp' if editor else ('dispatch138.cpp' if keys else 'live138.cpp')
    flags = ['-DADDY_DISPATCH_MS=1'] if ms else []
    if compiler(HERE / driver, exe, src, '-lgdi32', *flags).wait():
        raise RuntimeError('compiler failed for ' + tag)
    print('built', tag, flush=True)
    for p in (root/'dict').glob('*.bin'):
        try:
            os.link(p, run/p.name)
        except OSError:
            shutil.copyfile(p, run/p.name)
    out = private / 'output.tsv'
    command = [exe, source, out]
    if commits:
        command.append('--commits')
    env = dict(os.environ, ADDY_DATA=str(data), ADDY_TUNE='')

    def play(args):
        result = subprocess.run(args, env=env, creationflags=0x4000, capture_output=True, timeout=4800)
        if result.returncode or result.stderr:
            raise RuntimeError((tag, result.returncode, result.stdout[:150], result.stderr[:250]))
        print(tag, result.stdout.decode('ascii').strip(), flush=True)

    play(command)
    if verify_server:
        from interop138 import compile_app, stop, NO_WINDOW
        engine = run / 'private_server.exe'
        compile_app((64, src, src / 'EngineServer.cpp', engine, ['-mwindows', '-lgdi32', '-lpsapi']))
        remote = private / 'server.tsv'
        worker = subprocess.Popen([engine], env=env, creationflags=NO_WINDOW)
        try:
            play([exe, source, remote, '--server'])
            if worker.poll() is not None or remote.read_bytes() != out.read_bytes():
                raise RuntimeError('server stopped or key replay differs for ' + tag)
            print('PASS', tag, 'server replay identical to local, no fallback', flush=True)
        finally:
            stop(worker)
    if any(p.is_file() for p in data.rglob('*')):
        raise RuntimeError('unexpected test-profile write')
    return [line.split('\t') for line in out.read_text(encoding='utf8').splitlines()]


def collect(names, compare, ms=0):
    for name in names:
        rows = [row for key in SETS[name] for row in get_rows(key, LAB)]
        if compare:
            def saved(tag):
                path = LAB / (tag+str(ms)) / (name+'.txt')
                return [s.split('\t') for s in path.read_text(encoding='utf8').splitlines()]
            outputs = zip(saved('base'), saved('final'), strict=True)
        else:
            outputs = [(None, None)] * len(rows)
        for (raw, kana, target, *_), (old, new) in zip(rows, outputs, strict=True):
            if compare and not (old[0] == new[0] == kana):
                raise ValueError('stored answer reading mismatch')
            references = [old[1], new[1]] if compare else []
            yield name, raw, kana, target, references
            if raw.endswith('nn') and kana.endswith('ん'):
                yield 'terminal_n', raw[:-1], kana, target, references


def evaluate(rows, before, after):
    stats = collections.defaultdict(collections.Counter)
    for (name, raw, kana, target, ref), a, b in zip(rows, before, after, strict=True):
        group = stats[name]
        if not (a[0] == b[0] == raw and a[3] == b[3] == str(int(name == 'terminal_n'))):
            raise ValueError(f'unexpected reading or terminal n in {name}')
        group['n'] += 1
        for field, i in [('preview', 1), ('space', 2)]:
            ra, rb = right(target, a[i]), right(target, b[i])
            group[field+'_old'] += ra
            group[field+'_new'] += rb
            group[field+'_changed'] += a[i] != b[i]
            group[field+'_improved'] += rb and not ra
            group[field+'_regressed'] += ra and not rb
        for j, (ans, ver) in enumerate([(a, 'old'), (b, 'new')]):
            group['preview_space_same_'+ver] += ans[1] == ans[2]
            if ref:
                group['space_diff_from_sim_'+ver] += ans[2] != ref[j]
    for name, metrics in stats.items():
        print(name, dict(metrics))
    return stats


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('--old', type=Path, default=ROOT.parent/'v1.3.8')
    p.add_argument('--suite', default='test,h6test,short138,long138,senses138')
    p.add_argument('--compare-sim', action='store_true')
    p.add_argument('--out', type=Path)
    args = p.parse_args()
    rows = list(collect(args.suite.split(','), args.compare_sim))
    with tempfile.TemporaryDirectory(prefix='AddyLive-', dir=ROOT/'build') as work:
        folder = Path(work)
        source = folder / 'input.tsv'
        source.write_text(''.join(raw+'\t'+kana+'\n' for _, raw, kana, _, _ in rows),
                          encoding='utf8', newline='\n')
        digest = hashlib.sha256(source.read_bytes()).hexdigest()
        with ThreadPoolExecutor(2) as pool:
            base = pool.submit(replay, args.old.resolve(), 'base', source, folder)
            final = pool.submit(replay, ROOT, 'final', source, folder)
            report = dict(old=args.old.resolve().name, current=ROOT.name, ms=0, input_sha256=digest,
                          suites=evaluate(rows, base.result(), final.result()))
    if args.out:
        args.out.write_text(json.dumps(report, indent=2) + '\n', encoding='utf8')


if __name__ == '__main__':
    main()
