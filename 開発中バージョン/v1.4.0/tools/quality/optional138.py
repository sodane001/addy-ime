"""Check that a damaged v1.3.8 table disables only the new re-ranking step.

All modifications are made on private copies. A first pass over development
sentences selects probes on which the new model is demonstrably active.
Compare clause cuts, the committed text and the first five candidates.
"""
import argparse
import os
from pathlib import Path
import shutil
import struct
import subprocess
import tempfile
import zlib

ROOT = Path(__file__).resolve().parents[2]
LAB = ROOT / 'build/lab'
TARGETS = {'addy_glyph.bin': 40, 'addy_semantic.bin': 32}


def variants(name, original):
    h = TARGETS[name]
    yield 'missing', None
    yield 'truncated', original[:17]
    yield 'incomplete_body', original[:-13]
    yield 'bad_magic', b'FAIL' + original[4:]
    yield 'crc', original[:-1] + bytes((original[-1] ^ 1,))

    def changed(offset, fmt, value):
        # Bypass only the accidental damage test, to exercise the layout
        # and index validation following it in the read-only binary loader.
        buf = bytearray(original)
        struct.pack_into('<' + fmt, buf, offset, value)
        struct.pack_into('<I', buf, h - 4, zlib.crc32(memoryview(buf)[h:]))
        return buf

    if h == 40:
        chars, pairs = struct.unpack_from('<II', original, 16)
        ids = struct.unpack_from('<65536H', original, h)
        i, j = [k for k, n in enumerate(ids) if n >= 4][:2]
        yield 'invalid_index', changed(h, 'H', min(chars + 1, 65535))
        yield 'reserved_id', changed(h, 'H', 1)
        yield 'alias', changed(h + 2 * i, 'H', ids[j])
        yield 'bad_form', changed(h + 65536 * 2 + pairs * 4 + 12, 'H', 5)
        yield 'nan_weight', changed(len(original) - 4, 'f', float('nan'))
        # Deliberately well-formed model with a different weight and CRC.
        yield 'other_model', changed(len(original) - 4, 'B', original[-4] ^ 1)
    else:
        count, dim = struct.unpack_from('<II', original, 8)
        words = h + 65537 * 4
        yield 'invalid_index', changed(h + 4, 'I', 0xffffffff)
        yield 'invalid_length', changed(words + 12, 'H', 7)
        yield 'invalid_rank', changed(words + 14, 'H', 0)
        yield 'zero_norm', changed(words + count * 16, 'H', 0)
        yield 'invalid_norm', changed(words + count * 16, 'H', 64 * dim + 1)
        # Swap two components. The vector's length is unchanged.
        index = next(i for i in range(words + count * 18, len(original))
                     if original[i] >> 4 != original[i] & 15)
        yield 'other_model', changed(index, 'B', (original[index] >> 4) | ((original[index] & 15) << 4))


def main(a):
    rows = a.input.read_text(encoding='utf-8-sig').splitlines()[:1500]
    LAB.mkdir(exist_ok=True, parents=True)
    with tempfile.TemporaryDirectory(dir=LAB, prefix='optional138-') as directory:
        root = Path(directory)
        for file in a.dictionary.glob('*.bin'):
            if file.name not in TARGETS:
                try:
                    os.link(file, root / file.name)
                    continue
                except OSError:
                    pass
            shutil.copyfile(file, root / file.name)
        text = root / 'input.tsv'
        dst = root / 'output.tsv'

        def replay(inputs, tune=''):
            text.write_text('\n'.join(inputs) + '\n', encoding='utf8', newline='\n')
            dst.unlink(missing_ok=True)
            p = subprocess.run([a.exe, root, text, dst, '0'], env=dict(os.environ, ADDY_TUNE=tune, ADDY_CHECK_FIXED_TIME='1'),
                               capture_output=True, check=True, creationflags=0x8000000, timeout=90)
            if b'kana_mismatch=0 ' not in p.stdout or p.stderr:
                raise RuntimeError((p.stdout, p.stderr))
            results = [tuple(line.split('\t')[3:7]) for line in dst.read_text(encoding='utf8').splitlines()]
            if len(inputs) != len(results) or any(len(x) != 4 or not x[0] for x in results):
                raise AssertionError('unexpected replay output')
            return results

        off = 'rank138=0'
        changes = [r for r, x, y in zip(rows, replay(rows), replay(rows, off), strict=True) if x != y]
        probes = list(dict.fromkeys(changes[:80] + rows[:80]))
        enabled, disabled = replay(probes), replay(probes, off)
        if enabled == disabled:
            raise AssertionError('no observable difference with both tables enabled')
        print('observed changes', len(changes), 'out of', len(rows), 'selected', len(probes), flush=True)
        for name in TARGETS:
            path = root / name
            original = (a.dictionary / name).read_bytes()
            if path.samefile(a.dictionary / name):
                raise AssertionError('test requires private copies')
            for kind, blob in variants(name, original):
                path.unlink(missing_ok=True)
                if blob is not None:
                    path.write_bytes(blob)
                if replay(probes) != disabled:
                    raise AssertionError((name, kind))
                print('PASS', name, kind, len(probes), flush=True)
            path.write_bytes(original)
            if replay(probes) != enabled:
                raise AssertionError((name, 'restore'))
            print('PASS restored', name, len(probes), flush=True)


if __name__ == '__main__':
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('--exe', type=Path, default=LAB / 'releaseSim.exe')
    p.add_argument('--input', type=Path, default=LAB / 'h6dev.tsv')
    p.add_argument('--dictionary', type=Path, default=ROOT / 'dict')
    main(p.parse_args())
