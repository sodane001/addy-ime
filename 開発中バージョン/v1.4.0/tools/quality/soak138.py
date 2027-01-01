"""Repeated, reordered Space replay in one isolated Windows process.

Input is a fixed selection of bundled development sets. No personal data or
MS-IME. The test checks repeatability, including the displayed alternatives.
Supply builds of the same tools/sim/sim.cpp with different CPU options.
"""
import argparse
import ctypes
from hashlib import sha256
import json
import os
from pathlib import Path
import random
import re
import subprocess
import sys
import tempfile

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
from compare import ROOT, SETS, get_rows

SIZE = ctypes.c_size_t
DWORD = ctypes.c_uint32


class Counters(ctypes.Structure):
    _fields_ = [('cb', DWORD), ('faults', DWORD)] + [
        (name, SIZE) for name in ('peak_ws', 'ws', 'peak_paged', 'paged',
                                 'peak_nonpaged', 'nonpaged', 'pagefile', 'peak_pagefile', 'private')]


def sample(child):
    # Query only the simulator we just launched, via its existing Windows handle.
    kernel = ctypes.WinDLL('kernel32', use_last_error=True)
    mem = kernel.K32GetProcessMemoryInfo
    mem.argtypes = [ctypes.c_void_p, ctypes.POINTER(Counters), DWORD]
    handles = kernel.GetProcessHandleCount
    handles.argtypes = [ctypes.c_void_p, ctypes.POINTER(DWORD)]
    count = DWORD()
    obj = Counters(ctypes.sizeof(Counters))
    h = ctypes.c_void_p(int(child._handle))
    if not mem(h, ctypes.byref(obj), obj.cb) or not handles(h, ctypes.byref(count)):
        if child.poll() is None:
            raise ctypes.WinError(ctypes.get_last_error())
        return None
    return obj.private, obj.ws, count.value


def corpus(work, limit):
    unique = {}
    for name in ['short137', 'long137', 'dev', 'h6dev', 'daily', 'legacy']:
        for k in SETS[name]:
            for raw, reading, expected, *_ in get_rows(k, work):
                unique.setdefault((raw, reading), expected)
    items = list(unique)
    random.Random(138).shuffle(items)
    if limit > len(items):
        raise ValueError('too few distinct readings')
    return ['\t'.join([r, k, unique[r, k]]).encode('utf8') + b'\n' for r, k in items[:limit]]


def replay(label, sim, tables, rows, passes, folder, ref):
    n = len(rows)
    source, output = folder / 'inputs.tsv', folder / 'output.tsv'
    orders = []
    with source.open('wb') as f:
        for iteration in range(passes):
            order = list(range(n))
            if iteration % 3 == 1:
                order.reverse()
            if iteration % 3 == 2:
                random.Random(138 + iteration).shuffle(order)
            f.writelines(rows[i] for i in order)
            orders.append(order)
    env = dict(os.environ, ADDY_TUNE='', ADDY_CHECK_FIXED_TIME='1', ADDY_CHECK_LISTS='1')
    stats = []
    with subprocess.Popen([sim.resolve(), tables, source, output, '0'], creationflags=0x4000,
                          stdout=subprocess.PIPE, stderr=subprocess.PIPE, env=env) as proc:
        try:
            while True:
                try:
                    stdout, stderr = proc.communicate(timeout=2)
                    break
                except subprocess.TimeoutExpired:
                    obs = sample(proc)
                    if obs:
                        stats.append(obs)
                    if len(stats) % 30 == 0:
                        print(label, 'samples', len(stats), 'output bytes', output.stat().st_size, flush=True)
                    if len(stats) > 2400:
                        raise TimeoutError('long replay did not finish')
        except BaseException:
            if proc.poll() is None:
                proc.kill()
            proc.communicate()
            raise
    if proc.returncode or stderr or not re.fullmatch(
            rf'sentences={n*passes} kana_mismatch=0 avg_space_ms=[0-9.]+ msime=0', stdout.decode('ascii').strip()):
        raise RuntimeError((proc.returncode, stdout[:180], stderr[:180]))
    top_changes, segment_changes, alternative_changes = 0, 0, 0
    initial = ref is None
    baseline = [None] * n if initial else ref
    with output.open('rb') as answers:
        for iteration, order in enumerate(orders):
            for i in order:
                cols = answers.readline().rstrip(b'\r\n').split(b'\t')
                if len(cols) != 8 or not cols[3] or b'\t'.join(cols[:3]) + b'\n' != rows[i]:
                    raise ValueError(f'{label} invalid result in pass {iteration+1} row {i+1}')
                value = (cols[3], cols[4:6], cols[6:])
                if initial and not iteration:
                    baseline[i] = value
                a, b, c = baseline[i]
                top_changes += a != value[0]
                segment_changes += b != value[1]
                alternative_changes += c != value[2]
        if answers.read(1):
            raise ValueError('extra results')
    result = dict(passes=passes, conversions=n*passes, comparisons=n*(passes-int(initial)),
                  top_changes=top_changes, path_or_segment_changes=segment_changes,
                  alternatives_or_rank_changes=alternative_changes)
    if stats:
        result['memory_samples'] = len(stats)
        for i, key in enumerate(['private_bytes', 'working_set_bytes', 'open_handles']):
            vals = [item[i] for item in stats]
            result[key] = dict(peak_sampled=max(vals), last_sample=vals[-1],
                               middle_sample=vals[len(vals)//2])
    print(label, result, flush=True)
    return result, baseline


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('native', type=Path)
    p.add_argument('--x86', type=Path)
    p.add_argument('--scalar', type=Path)
    p.add_argument('--dict', type=Path, default=ROOT / 'dict')
    p.add_argument('--work', type=Path, default=ROOT / 'build/lab')
    p.add_argument('--rows', type=int, default=24576)
    p.add_argument('--passes', type=int, default=6)
    p.add_argument('--out', type=Path)
    a = p.parse_args()
    if a.rows < 1 or a.passes < 2:
        p.error('positive row count and at least 2 passes required')
    rows = corpus(a.work, a.rows)
    data = dict(rows=len(rows), input_sha256=sha256(b''.join(rows)).hexdigest(), builds={})
    with tempfile.TemporaryDirectory(prefix='AddySoak-') as temp:
        ref = None
        for name in ['native', 'x86', 'scalar']:
            exe = getattr(a, name)
            if exe:
                count = a.passes if ref is None else 1
                data['builds'][name], ref = replay(name, exe, a.dict, rows, count, Path(temp), ref)
    if a.out:
        a.out.write_text(json.dumps(data, indent=2) + '\n', encoding='utf8')
    if any(x['top_changes'] or x['path_or_segment_changes'] or x['alternatives_or_rank_changes']
           for x in data['builds'].values()):
        raise SystemExit('Differences detected. See the counts above.')


if __name__ == '__main__':
    main()
