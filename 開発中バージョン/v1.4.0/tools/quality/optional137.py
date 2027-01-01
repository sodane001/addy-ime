"""Verify isolated replay with absent or damaged v1.3.7 context files."""
from pathlib import Path
import os
import shutil
import subprocess
import struct
import tempfile
import zlib

BASE=Path(__file__).resolve().parents[2]
LAB=BASE/'build/lab'
TARGETS={'addy_span.bin':40,'addy_examples.bin':32}

def main():
    src=BASE/'dict'
    inputs=LAB/'h6dev.tsv'
    rows=inputs.read_text(encoding='utf8').splitlines()[:480]
    with tempfile.TemporaryDirectory(dir=LAB,prefix='optional137-') as directory:
        root=Path(directory)
        for file in src.glob('*.bin'):
            if file.name not in TARGETS:
                try:os.link(file,root/file.name)
                except OSError:shutil.copyfile(file,root/file.name)
        for name in TARGETS:
            shutil.copyfile(src/name,root/name)
        text=root/'input.tsv'
        text.write_text('\n'.join(rows)+'\n',encoding='utf8')
        def replay(tune):
            dst=root/'result.tsv'
            p=subprocess.run([LAB/'releaseSim.exe',root,text,dst,'0'],
                             env=dict(os.environ,ADDY_TUNE=tune,ADDY_CHECK_FIXED_TIME='1'),capture_output=True,check=True,
                             creationflags=0x8000000,timeout=60)
            assert b'kana_mismatch=0' in p.stdout and not p.stderr
            result=[row.split('\t')[3] for row in dst.read_text(encoding='utf8').splitlines()]
            assert len(result)==len(rows) and all(result)
            return result
        standard=replay('')
        disabled=replay('span137=0')
        print('enabled / disabled changes',sum(x!=y for x,y in zip(standard,disabled)),flush=True)
        for name,header in TARGETS.items():
            path=root/name
            data=bytearray(path.read_bytes())
            path.unlink()
            for kind in ('missing','truncated','crc','invalid_index'):
                if kind=='truncated':path.write_bytes(data[:17])
                if kind=='crc':
                    data[-1]^=1
                    path.write_bytes(data)
                    data[-1]^=1
                if kind=='invalid_index':
                    buf=bytearray(data)
                    if header==40:
                        struct.pack_into('<H',buf,40,65535)
                    else:
                        struct.pack_into('<I',buf,32+65536+12,0xffffffff)
                    struct.pack_into('<I',buf,header-4,zlib.crc32(buf[header:]))
                    path.write_bytes(buf)
                if replay('')!=disabled:raise AssertionError((name,kind))
                print('PASS',name,kind,len(rows),flush=True)
            path.write_bytes(data)
        assert replay('')==standard
        print('PASS restored',len(rows))

if __name__=='__main__':
    main()
