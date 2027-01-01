"""Read-only comparison of v1.3.8's Inno Setup 6.7.3 solid stream with its inputs.

Designed for our unencrypted single-volume LZMA2 build and exact [Files] order.
This does not execute setup, process scripts or check Windows registration. Treat
any change to the compiler, compression method or layout as a new format.
"""
import argparse
import hashlib
import json
import lzma
from pathlib import Path
import re

ROOT = Path(__file__).resolve().parents[2]
NAME = 'AddyIME_Setup_v1.3.8.exe'
BLOCK = 1 << 20
BRANCH = re.compile(rb'[\xe8\xe9]....', re.S)


def undo_branches(data, offset):
    """Restore 24-bit relative call/jump operands within each 64 KiB slice."""
    out = bytearray(data)
    for base in range(0, len(data), 65536):
        for match in BRANCH.finditer(data, base, min(base + 65536, len(data))):
            i = match.start() + 1
            if data[i + 3] in (0, 255):
                address = int.from_bytes(data[i:i+3], 'little')
                rel = (address - (offset + i + 4)) & 0xffffff
                out[i:i+3] = rel.to_bytes(3, 'little')
                if rel & 0x800000:
                    out[i+3] ^= 255
    return out


class SolidStream:
    def __init__(self, stream):
        self.file = stream
        header = self.file.read(4 << 20)
        start = header.find(b'zlb\x1a')
        if not header.startswith(b'MZ') or start < 0 or start + 5 > len(header):
            raise ValueError('unexpected installer or missing solid stream')
        val = header[start + 4]
        if val > 32:
            raise ValueError('unsupported LZMA2 dictionary size')
        self.file.seek(start + 5)
        options = {'id': lzma.FILTER_LZMA2, 'dict_size': (2 | (val & 1)) << (val // 2 + 11)}
        self.decoder = lzma.LZMADecompressor(format=lzma.FORMAT_RAW, filters=[options])

    def read(self, n):
        buf = bytearray()
        while len(buf) < n and not self.decoder.eof:
            compressed = b''
            if self.decoder.needs_input:
                compressed = self.file.read(BLOCK)
                if not compressed:
                    raise ValueError('truncated LZMA2 stream')
            buf.extend(self.decoder.decompress(compressed, max_length=n-len(buf)))
        return buf


def verify(root):
    setup = root / 'build/installer' / NAME
    iss = root / 'installer/AddyIME.iss'
    script = iss.read_text(encoding='utf-8-sig')
    files = re.findall(r'^Source:\s*"([^"]+)"', script, re.M | re.I)
    if len(files) != 23 or 'SolidCompression=yes' not in script or 'Compression=lzma2/normal' not in script:
        raise ValueError('unexpected Inno source layout')
    entries = []
    with setup.open('rb') as exe:
        sha = hashlib.file_digest(exe, 'sha256').hexdigest()
        exe.seek(0)
        solid = SolidStream(exe)
        for file in files:
            path = (iss.parent / file.replace('\\', '/')).resolve(strict=True)
            relative = path.relative_to(root).as_posix()
            h = hashlib.sha256()
            offset = 0
            with path.open('rb') as original:
                while expected := original.read(BLOCK):
                    actual = solid.read(len(expected))
                    if path.suffix.lower() in ('.dll', '.exe'):
                        actual = undo_branches(actual, offset)
                    if expected != actual:
                        where = next((j for j, (x, y) in enumerate(zip(expected, actual)) if x != y), len(actual))
                        raise ValueError(f'{relative} differs at byte {offset + where}')
                    h.update(actual)
                    offset += len(actual)
            entries.append({'path': relative, 'bytes': offset, 'sha256': h.hexdigest()})
            print('PASS', relative, offset, flush=True)
        if solid.read(1) or not solid.decoder.eof:
            raise ValueError('unexpected extra payload')
    total = sum(entry['bytes'] for entry in entries)
    print(f'PASS {len(entries)} files, {total} bytes in solid stream')
    return {'installer': NAME, 'sha256': sha, 'bytes_unpacked': total, 'files': entries}


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--root', type=Path, default=ROOT)
    parser.add_argument('--out', type=Path)
    args = parser.parse_args()
    result = verify(args.root.resolve())
    if args.out:
        args.out.write_text(json.dumps(result, indent=2, ensure_ascii=False) + '\n', encoding='utf-8')
