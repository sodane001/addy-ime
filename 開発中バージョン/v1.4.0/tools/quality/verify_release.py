r"""Verify a staged Windows Addy IME v1.4.0 build without launching any program.

  python -I -B -X utf8 tools/quality/verify_release.py
  python -I -B -X utf8 tools/quality/verify_release.py --manifest tools/quality/results/release.json
  python -I -B -X utf8 tools/quality/verify_release.py --build C:\work\build --installer-sha256 HEX

Checks the staged files and the Inno source manifest. The installer, application
and DLLs are never run or registered. To verify a transferred installer, supply
the SHA-256 printed by the original build.
"""
import argparse
import ctypes
import hashlib
import json
import mmap
import os
from pathlib import Path
import re
import struct
import sys
import zlib

ROOT = Path(__file__).resolve().parents[2]
VERSION = '1.4.0'
SETUP = f'AddyIME_Setup_v{VERSION}.exe'
PROGRAMS = {'AddyIME.Engine.exe': 64, 'AddyIME.dll': 64, 'AddyIME32.dll': 32, 'AddyIME.App.exe': 64}
EXPORTS = {'DllGetClassObject', 'DllCanUnloadNow', 'DllRegisterServer', 'DllUnregisterServer'}
TABLES = {'dict': b'ADDY', 'en': b'ADEN', 'net': b'ADDY', 'extra': b'ADDY',
          'lm': b'ADLM', 'stat': b'ADST', 'use': b'ADUS', 'ctx': b'ADCT', 'short': b'ADSP', 'cues': b'ADSC',
          'span': b'ADNG', 'examples': b'ADEX', 'semantic': b'ADSV', 'glyph': b'ADGL'}


def require(ok, problem):
    if not ok:
        raise ValueError(problem)


def sha256(path):
    with path.open('rb') as f:
        return hashlib.file_digest(f, 'sha256').hexdigest().upper()


def version_info(path):
    """Read fixed resource fields, independent of the selected UI language."""
    lib = ctypes.WinDLL('version.dll', use_last_error=True)
    ui, ptr, text = ctypes.c_uint32, ctypes.c_void_p, ctypes.c_wchar_p
    size = lib.GetFileVersionInfoSizeW
    size.argtypes, size.restype = [text, ptr], ui
    read = lib.GetFileVersionInfoW
    read.argtypes, read.restype = [text, ui, ui, ptr], ctypes.c_int
    query = lib.VerQueryValueW
    query.argtypes, query.restype = [ptr, text, ctypes.POINTER(ptr), ctypes.POINTER(ui)], ctypes.c_int
    n = size(str(path), None)
    require(0 < n <= 16 * 1024 * 1024, 'missing or invalid version resource')
    data = ctypes.create_string_buffer(n)
    result, length = ptr(), ui()
    require(read(str(path), 0, n, data) and query(data, '\\', ctypes.byref(result), ctypes.byref(length))
            and length.value >= 52, 'cannot read VS_FIXEDFILEINFO')
    fields = struct.unpack('<13I', ctypes.string_at(result, 52))
    require(fields[0] == 0xFEEF04BD, 'bad VS_FIXEDFILEINFO signature')

    def number(hi, lo):
        return f'{hi >> 16}.{hi & 65535}.{lo >> 16}.{lo & 65535}'

    return number(*fields[2:4]), number(*fields[4:6]), fields[9]


def dll_exports(pe, table, sections):
    """Read named exports from the on-disk sections, without loading the DLL."""
    def offset(rva, length=1):
        for address, size, raw in sections:
            relative = rva - address
            if 0 <= relative and relative + length <= size:
                return raw + relative
        raise ValueError('invalid export RVA')

    at = offset(table, 40)
    nfunc, nname, functions, names, ordinals = struct.unpack_from('<5I', pe, at + 20)
    require(0 < nname <= 65536 and 0 < nfunc <= 65536, 'invalid export count')
    functions, names = offset(functions, 4*nfunc), offset(names, 4*nname)
    ordinals = offset(ordinals, 2*nname)
    result = set()
    for i in range(nname):
        ordinal, = struct.unpack_from('<H', pe, ordinals + 2*i)
        require(ordinal < nfunc, 'export ordinal out of range')
        function, = struct.unpack_from('<I', pe, functions + 4*ordinal)
        name, = struct.unpack_from('<I', pe, names + 4*i)
        begin = offset(name)
        end = pe.find(b'\0', begin, begin + 1024)
        require(end > begin and function, 'invalid named export')
        result.add(pe[begin:end].decode('ascii'))
    return result


def inspect_pe(path, bits, installer=False):
    dll = path.suffix.lower() == '.dll'
    with path.open('rb') as f, mmap.mmap(f.fileno(), 0, access=mmap.ACCESS_READ) as pe:
        require(pe[:2] == b'MZ', 'missing MZ signature')
        start, = struct.unpack_from('<I', pe, 0x3c)
        require(pe[start:start+4] == b'PE\0\0', 'missing PE signature')
        machine, count, optional, flags = struct.unpack_from('<HH12xHH', pe, start + 4)
        base = start + 24
        magic, = struct.unpack_from('<H', pe, base)
        width = {(0x14c, 0x10b): 32, (0x8664, 0x20b): 64}.get((machine, magic))
        require(width and (bits is None or width == bits), f'wrong PE architecture, got {width}')
        require(flags & 2 and bool(flags & 0x2000) == dll, 'incorrect EXE/DLL flags')
        subsystem, = struct.unpack_from('<H', pe, base + 68)
        # A DLL has no entry-point UI. MinGW may mark it as either CUI or GUI.
        require(subsystem in ((2, 3) if dll else (2,)), 'unexpected Windows subsystem')
        directories = 112 if width == 64 else 96
        require(optional >= directories + 8 and 1 <= count <= 96, 'invalid PE header')
        sections = [struct.unpack_from('<3I', pe, base + optional + 40*i + 12) for i in range(count)]
        image_end = max(raw + size for _, size, raw in sections)
        require(image_end <= len(pe), 'truncated PE sections')
        if installer:
            require(len(pe) > image_end, 'missing installer payload')
        if dll:
            table, = struct.unpack_from('<I', pe, base + directories)
            missing = EXPORTS - dll_exports(pe, table, sections)
            require(not missing, f'missing COM exports: {sorted(missing)}')
    file_ver, product_ver, file_type = version_info(path)
    require(file_ver == VERSION + '.0' and product_ver.startswith(VERSION + '.'),
            f'wrong version: file={file_ver} product={product_ver}')
    require(file_type == (2 if dll else 1), f'unexpected resource file type {file_type}')
    return f'{width}-bit {"DLL exports=4/4" if dll else "EXE"} file={file_ver} product={product_ver}'


def context_info(path, span=False, glyph=False):
    """Match ADCT, ADNG and ADGL in src/ime_core/ContextModel.h."""
    header = struct.Struct('<4s9I')
    with path.open('rb') as f:
        magic, ver, hidden, dim, chars, bigrams, forms, pairs, size, crc = header.unpack(f.read(header.size))
        if glyph:
            require(magic == b'ADGL' and ver == 1 and pairs == 0 and forms == chars-4, 'invalid ADGL index')
        elif span:
            require(magic == b'ADNG' and ver == 1 and pairs == 0 and 1 <= forms <= 250000, 'invalid ADNG index')
        else:
            require(magic == b'ADCT' and ver in (3, 4) and 1 <= forms <= 65535 and 1 <= pairs <= 1000000,
                    'invalid ADCT index')
        require((hidden, dim) == (160, 128) and 5 <= chars <= 65536 and bigrams <= 100000, 'invalid encoder')
        kind = magic.decode('ascii')
        floats = 2 * (4 * hidden) * (1 + hidden + dim) + (1 + 2 * hidden) * dim
        if ver == 4:
            floats += (hidden + 1) * 2 * dim + (2 * hidden + dim + 1) * dim + (dim + 1) * dim
        expected = (65536*2 + bigrams*4 + (forms + pairs)*16
                    + (chars + bigrams + 1 + forms)*(4 + dim) + floats*4)
        require(expected == size == path.stat().st_size - header.size, f'invalid {kind} payload size')
        actual = 0
        while block := f.read(1024 * 1024):
            actual = zlib.crc32(block, actual)
        require(actual == crc, f'{kind} payload CRC mismatch')
        if span or glyph:
            if glyph:
                f.seek(header.size)
                char_ids = struct.unpack('<65536H', f.read(65536*2))
                require(all(3 <= v < chars for v in char_ids), 'invalid ADGL alphabet')
                require(sum(v > 3 for v in char_ids) == forms, 'unexpected ADGL alphabet size')
                indices = set()
            f.seek(header.size + 65536*2 + bigrams*4)
            previous = ''
            for _ in range(forms):
                text, n, count = struct.unpack('<12sHH', f.read(16))
                word = text[:2*n].decode('utf-16le')
                require(1 <= n <= 5 and count and word > previous, f'invalid {kind} spelling')
                if glyph:
                    require(n == 1 and char_ids[ord(word)] >= 4, 'invalid ADGL form')
                    indices.add(char_ids[ord(word)])
                previous = word
            if glyph:
                require(len(indices) == forms, 'duplicate ADGL character index')
    return f'{kind} v{ver} forms={forms} pairs={pairs} payload={size} CRC32={crc:08X}'


def short_info(path):
    """Independently validate the ordered ADSP index and full UTF-16 pool."""
    header = struct.Struct('<4s5I')
    index = struct.Struct('<IBBBB')
    with path.open('rb') as f:
        magic, ver, rows, units, size, crc = header.unpack(f.read(header.size))
        require(magic == b'ADSP' and ver == 1 and 1 <= rows <= 1000000, 'invalid ADSP header')
        require(size == index.size * rows + units * 2 == path.stat().st_size - header.size
                and path.stat().st_size <= 64 << 20, 'invalid ADSP size')
        data = f.read()
    require(zlib.crc32(data) == crc, 'ADSP checksum mismatch')
    text = data[index.size*rows:].decode('utf-16le')
    require(len(text) == units, 'invalid ADSP UTF-16 pool')
    offset, prev = 0, ''
    for i in range(rows):
        start, length, gloss, count, kind = index.unpack_from(data, index.size * i)
        require(start == offset and 2 <= length <= 32 and 1 <= gloss <= 40 and 1 <= kind <= 4,
                'bad ADSP entry')
        require(count >= 2 if kind in (2, 3) else count == 0, 'bad ADSP frequency')
        key = text[start:start+length]
        offset += length + gloss
        require(offset <= units and key > prev and re.fullmatch('[ぁ-ゖー]+', key), 'bad ADSP reading')
        prev = key
    require(offset == units, 'ADSP unreferenced data')
    return f'ADSP v{ver} entries={rows} payload={size} CRC32={crc:08X}'


def cue_info(path):
    """Check every name, offset, sorted association key and fixed-point value."""
    header = struct.Struct('<4s5I')
    index = struct.Struct('<12sIHHI')
    with path.open('rb') as f:
        magic, ver, rows, keys, size, crc = header.unpack(f.read(header.size))
        require(magic == b'ADSC' and ver == 1 and 0 < rows <= 100000, 'invalid ADSC header')
        require(size == index.size * rows + keys * 6 == path.stat().st_size - header.size
                and path.stat().st_size <= 64 << 20, 'invalid ADSC size')
        data = f.read()
    require(zlib.crc32(data) == crc, 'ADSC checksum mismatch')
    offset, prev = 0, ''
    base = index.size * rows
    for i in range(rows):
        name, start, length, annotated, _ = index.unpack_from(data, index.size * i)
        word = name.decode('utf-16le').rstrip('\0')
        require(prev < word and re.fullmatch('[一-鿿][一-鿿々ぁ-ゖァ-ヺー]{0,5}', word),
                'bad ADSC spelling')
        require(start == offset and 1 <= length <= 256 and 0 < annotated
                and start + length <= keys, 'invalid ADSC index')
        last = 0
        for j in range(start, start + length):
            key, = struct.unpack_from('<I', data, base + j*4)
            weight, = struct.unpack_from('<H', data, base + keys*4 + j*2)
            require(key > last and 0 < weight <= 2560, 'invalid ADSC association')
            last = key
        offset += length
        prev = word
    require(offset == keys, 'ADSC unreferenced entries')
    return f'ADSC v{ver} spellings={rows} keys={keys} payload={size} CRC32={crc:08X}'


def examples_info(path):
    with path.open('rb') as f:
        h = struct.Struct('<4s7I')
        magic, version, words, examples, letters, reserved, size, crc = h.unpack(f.read(h.size))
        require(magic == b'ADEX' and version == 1 and reserved == 0 and
                1 <= words <= 150000 and words <= examples <= 2000000, 'invalid ADEX header')
        require(size == 65536 + words*20 + examples*8 + letters*2 == path.stat().st_size - h.size,
                'invalid ADEX payload size')
        payload = f.read()
    require(zlib.crc32(payload) == crc, 'invalid ADEX CRC')
    prev, first = '', 0
    for key, start, length, count in struct.iter_unpack('<12sIHH', payload[65536:65536+20*words]):
        text = key[:length*2].decode('utf-16le')
        require(1 <= length <= 6 and prev < text and start == first and 0 < count <= 4096,
                'invalid ADEX lookup')
        prev = text
        first += count
    require(first == examples, 'ADEX count mismatch')
    begin, position = 65536+20*words, 0
    for start,left,right in struct.iter_unpack('<IHH', payload[begin:begin+8*examples]):
        require(start == position and 0 < left+right <= 64, 'invalid ADEX sample')
        position += left+right
    require(position == letters, 'ADEX text length mismatch')
    return f'ADEX v{version} words={words} examples={examples} CRC32={crc:08X}'


def semantic_info(path):
    """Independent 4-bit decoder. Check the index and each cached norm."""
    with path.open('rb') as f:
        h = struct.Struct('<4s7I')
        magic, ver, count, dim, skip, reserved, size, crc = h.unpack(f.read(h.size))
        require(magic == b'ADSV' and ver == 2 and 0 < count <= 500000 and
                not reserved and 16 <= dim <= 300 and not dim % 4 and skip+dim <= 300, 'invalid ADSV header')
        require(size == 65537*4 + count*(18+dim//2) == path.stat().st_size-h.size, 'invalid ADSV size')
        data = f.read()
    require(zlib.crc32(data) == crc, 'ADSV checksum mismatch')
    first = struct.unpack_from('<65537I', data)
    start = 65537*4
    squares = struct.unpack_from(f'<{count}H', data, start+16*count)
    norms = [(int(v & 15)-8)**2 + ((v >> 4)-8)**2 for v in range(256)]
    b = start+18*count
    prior = ''
    require(not first[0] and first[-1] == count, 'ADSV index bounds')
    for code in range(65536):
        require(first[code] <= first[code+1] <= count, 'unsorted ADSV offsets')
        for idx in range(first[code], first[code+1]):
            key, length, rank = struct.unpack_from('<12sHH', data, start+16*idx)
            word = key[:length*2].decode('utf-16le')
            require(1 <= length <= 6 and word > prior and ord(word[0]) == code and
                    0 < rank <= 16384 and not any(key[length*2:]), 'invalid ADSV entry')
            require(0 < squares[idx] == sum(map(norms.__getitem__, data[b:b+dim//2])),
                    'invalid ADSV squared norm')
            b += dim//2
            prior = word
    require(b == len(data), 'ADSV trailing data')
    return f'ADSV v{ver} words={count} dimensions={dim} CRC32={crc:08X}'


def check_manifest():
    script = (ROOT / 'installer/AddyIME.iss').read_text(encoding='utf-8-sig')
    require(f'#define MyAppVersion "{VERSION}"' in script, 'incorrect setup version')
    files = script.split('[Files]', 1)[-1].split('\n[', 1)[0]
    entries = re.findall(r'(?im)^Source:\s*"([^"]+)"(.*)$', files)
    listed = {Path(src).name: (src, flags) for src, flags in entries}
    assets = {'TERMS.txt', 'THIRD_PARTY.txt', 'addy_icon.ico', 'addy_logo.png', 'addy_logo_dark.png'}
    expected = set(PROGRAMS) | {f'addy_{k}.bin' for k in TABLES} | assets
    require(expected <= listed.keys(), f'missing [Files] entries: {sorted(expected - listed.keys())}')
    for name in assets:
        require((ROOT / 'installer' / listed[name][0]).is_file(), f'missing asset {name}')
    for name in PROGRAMS:
        require(Path(listed[name][0]) == Path('..', 'build', 'bin', name), f'wrong installer source for {name}')
    for k in TABLES:
        name = f'addy_{k}.bin'
        src, flags = listed[name]
        file = ROOT / 'dict' / name
        require((ROOT / 'installer' / src).resolve() == file.resolve(), f'wrong installer source for {name}')
        check = re.search(r"ShouldInstallDictFile\('([^']+)',\s*(\d+)\)", flags)
        if check:
            require(check[1] == name and int(check[2]) == file.stat().st_size, f'stale size check for {name}')
        if k in ('ctx', 'use', 'short', 'cues', 'span', 'examples', 'semantic', 'glyph'):
            require('Check:' not in flags, f'{name} must update unconditionally')
            require("MoveInUseFileAside(AppDir + '\\" + name + "')" in script, f'missing replacement for {name}')
    return f'{len(expected)} required entries in installer source'


def check_table(bin_dir, key):
    name = f'addy_{key}.bin'
    source, copy = ROOT / 'dict' / name, bin_dir / name
    length = copy.stat().st_size
    require(length >= 16 and length == source.stat().st_size, 'empty or inconsistent file size')
    with copy.open('rb') as f:
        require(f.read(4) == TABLES[key], 'incorrect dictionary signature')
    info = ' ' + context_info(copy, key == 'span', key == 'glyph') if key in ('ctx','span','glyph') else ''
    if key == 'semantic':
        info = ' ' + semantic_info(copy)
    if key in ('semantic','glyph'):
        rank = (ROOT/'src/ime_core/Rank138.inc').read_text(encoding='utf8')
        with copy.open('rb') as f:
            f.seek(28 if key=='semantic' else 36)
            crc, = struct.unpack('<I',f.read(4))
        require(f'{key.title()}Crc = 0x{crc:08X}u;' in rank, 'ranker / model mismatch')
    if key == 'short':
        info = ' ' + short_info(copy)
    if key == 'examples':
        info = ' ' + examples_info(copy)
    if key == 'cues':
        info = ' ' + cue_info(copy)
    digest = sha256(copy)
    require(digest == sha256(source), 'staged copy differs from dict')
    return f'{length} bytes SHA256={digest}{info}'


def check_installer(path, expected):
    summary = inspect_pe(path, None, installer=True)
    digest = sha256(path)
    sidecar = path.with_suffix('.exe.sha256')
    if sidecar.exists():
        require(sidecar.read_text(encoding='ascii').split() == [digest, path.name], 'bad checksum file')
    if expected:
        require(digest == expected.upper(), 'installer SHA-256 mismatch')
    return f'{summary} {path.stat().st_size} bytes SHA256={digest}'


def check_notices(folder):
    for name in ('TERMS.txt', 'THIRD_PARTY.txt'):
        require(sha256(ROOT/name) == sha256(folder/name), 'incorrect notice '+name)
    text = (folder/'THIRD_PARTY.txt').read_text(encoding='utf-8-sig')
    require(all(s in text for s in ('chiVe v1.3', 'Works Applications', 'bert-base-japanese-char-v3',
                                    'Apache License', 'END OF TERMS AND CONDITIONS')), 'incomplete third-party notices')
    return '2 matching documents'


def manifest(build, path, write):
    """Only hash files in the known build layout, never paths supplied by JSON."""
    products = set(PROGRAMS) | {'TERMS.txt', 'THIRD_PARTY.txt'} | {f'addy_{k}.bin' for k in TABLES}
    names = [f'bin/{n}' for n in sorted(products, key=str.casefold)]
    names += [f'installer/{SETUP}', f'installer/{SETUP}.sha256']
    files = {n:{'bytes': (build/n).stat().st_size, 'sha256':sha256(build/n).lower()} for n in names}
    result = {'version':VERSION, 'files':files}
    if write:
        require(path.suffix == '.json', 'specify an output JSON file')
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_text(json.dumps(result,ensure_ascii=False,indent=2)+'\n',encoding='utf8',newline='\n')
    expected = json.loads(path.read_text(encoding='utf8'))
    require(result == expected, 'build does not match the reference manifest')
    return f'{len(files)} files verified'


def source_manifest(path):
    """Check release inputs against the snapshot taken before building."""
    ignore = {'bin', 'obj', 'build', '.vs', '__pycache__'}
    files = [ROOT / name for name in ('build.ps1', 'TERMS.txt', 'THIRD_PARTY.txt')]
    files.extend((ROOT / 'dict').glob('*.bin'))
    for directory in ('src/ime_core', 'src/ui_app', 'installer', 'assets'):
        files.extend(p for p in (ROOT / directory).rglob('*') if p.is_file()
                     and ignore.isdisjoint(p.relative_to(ROOT).parts))
    actual = {}
    for p in files:
        p.resolve().relative_to(ROOT)
        name = p.relative_to(ROOT).as_posix()
        actual[name] = dict(path=name, bytes=p.stat().st_size, sha256=sha256(p).lower())
    rows = json.loads(path.read_text(encoding='utf-8-sig'))
    expected = {r['path']: r for r in rows}
    require(len(rows) == len(expected), 'duplicate release input')
    differences = [k for k in sorted(actual.keys() | expected.keys()) if actual.get(k) != expected.get(k)]
    require(not differences, 'inputs changed: ' + ', '.join(differences[:10]))
    return f'{len(actual)} source, data and asset files verified'


def main():
    ap = argparse.ArgumentParser(description='Check a staged Addy IME build without installing it.')
    ap.add_argument('--build', type=Path, default=ROOT / 'build', help='folder containing bin and installer')
    ap.add_argument('--installer-sha256', help='expected hash when checking a copy')
    ap.add_argument('--sources', type=Path, help='verify source and data files against the release snapshot')
    manifest_options = ap.add_mutually_exclusive_group()
    manifest_options.add_argument('--manifest',type=Path,help='compare all staged files to a known release')
    manifest_options.add_argument('--write-manifest',type=Path,help='write hashes after all other checks pass')
    args = ap.parse_args()
    if os.name != 'nt':
        ap.error('Windows is required to read PE version resources')
    build = args.build.resolve()
    print(f'Addy IME v{VERSION}  {build}')
    failed = 0

    def check(name, func, *params):
        nonlocal failed
        try:
            print(f'OK    {name}  {func(*params)}')
        except (OSError, ValueError, struct.error, KeyError, TypeError) as error:
            failed += 1
            print(f'FAIL  {name}  {error}', file=sys.stderr)

    check('AddyIME.iss', check_manifest)
    if args.sources:
        check('Release inputs', source_manifest, args.sources)
    check('Notices', check_notices, build / 'bin')
    for program, bits in PROGRAMS.items():
        check(program, inspect_pe, build / 'bin' / program, bits)
    for key in TABLES:
        check(f'addy_{key}.bin', check_table, build / 'bin', key)
    check(SETUP, check_installer, build / 'installer' / SETUP, args.installer_sha256)
    if not failed and (args.manifest or args.write_manifest):
        check('SHA-256 manifest', manifest, build, args.manifest or args.write_manifest, bool(args.write_manifest))
    print(f'Checks failed: {failed}')
    return int(failed != 0)


if __name__ == '__main__':
    sys.exit(main())
