"""Exercise the shipped engine when a v1.3.6 table cannot be used.

The executable is tools/sim/sim.cpp compiled against this tree. Only a new
temporary directory gets test copies. All runs use the isolated replay profile.
"""
import argparse
import os
from pathlib import Path
import shutil
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[2]
TABLES = ('addy_short.bin', 'addy_cues.bin')


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument('--exe', type=Path, default=ROOT/'build/lab/releaseSim.exe')
    ap.add_argument('--dict', type=Path, default=ROOT/'build/bin')
    args = ap.parse_args()
    inputs = Path(__file__).with_name('examples136.tsv')
    gold = [r.split('\t') for r in inputs.read_text(encoding='utf-8-sig').splitlines()]
    if not gold or not args.exe.is_file():
        raise ValueError('missing input or simulator')
    lab = (ROOT/'build/lab').resolve()
    lab.mkdir(exist_ok=True, parents=True)
    data = {name: (args.dict/name).read_bytes() for name in TABLES}
    env = dict(os.environ, ADDY_TUNE='')
    env.pop('ADDY_CHECK_LISTS', None)
    with tempfile.TemporaryDirectory(prefix='tables-', dir=lab) as tmp:
        folder = Path(tmp).resolve()
        if folder.parent != lab or not folder.name.startswith('tables-'):
            raise ValueError('unexpected scratch location')
        for source in args.dict.glob('*.bin'):
            if source.name not in TABLES:
                shutil.copyfile(source, folder/source.name)

        def run(tag):
            out = folder/(tag+'.tsv')
            subprocess.run([args.exe.resolve(), folder, inputs, out, '0'], check=True,
                           env=env, capture_output=True, timeout=60)
            rows = [r.split('\t') for r in out.read_text(encoding='utf8').splitlines()]
            if len(rows) != len(gold) or any(len(b)<4 or a[:3] != b[:3] or not b[3]
                                             for a, b in zip(gold, rows)):
                raise ValueError(f'{tag} lost a reading or conversion')
            return [b[3] for b in rows]

        for missing in (TABLES[:1], TABLES[1:], TABLES):
            for name, payload in data.items():
                path = folder/name
                if name in missing:
                    path.unlink(missing_ok=True)
                else:
                    path.write_bytes(payload)
            expected = run('missing')
            for mode in ('truncated', 'bad_crc'):
                for name in missing:
                    payload = bytearray(data[name])
                    payload[-1] ^= 1
                    (folder/name).write_bytes(payload[:12] if mode=='truncated' else payload)
                if run(mode) != expected:
                    raise ValueError(f'{missing} {mode} did not behave as unavailable')
            print('PASS', ', '.join(missing), 'missing, truncated and damaged,', len(gold), 'examples')
        for name, payload in data.items():
            (folder/name).write_bytes(payload)
        if run('restored') != [a[2] for a in gold]:
            raise ValueError('restoring the shipped tables did not restore the expected spellings')
        print('PASS restored both tables,', len(gold), 'examples')


if __name__ == '__main__':
    main()
