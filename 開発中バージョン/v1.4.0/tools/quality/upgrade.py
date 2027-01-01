"""Exercise an upgrade with two engine versions and a fresh, disposable profile."""
from pathlib import Path
import argparse
import hashlib
import os
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[2]


def build(core, out):
    return subprocess.Popen([
        'x86_64-w64-mingw32-g++', '-std=c++17', '-O2', '-DUNICODE', '-D_UNICODE', '-municode', '-static',
        '-I', core, Path(__file__).with_suffix('.cpp'), '-o', out,
        '-lole32', '-loleaut32', '-luuid', '-luser32', '-ladvapi32', '-lshell32',
    ])


def snapshot(folder):
    return {p.name: hashlib.sha256(p.read_bytes()).digest() for p in folder.iterdir() if p.is_file()}


def app_storage(version, source, profile):
    """Exercise the real C# file readers and writers, redirecting only AppData."""
    code = (source / 'src/ui_app/Models/AddyData.cs').read_text(encoding='utf-8-sig')
    key = 'Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData)'
    if code.count(key) != 1 or code.count('Environment.GetFolderPath') != 1:
        raise ValueError('storage root changed')
    code = code.replace(key, 'Environment.GetEnvironmentVariable("ADDY_TEST_PROFILE") ?? throw new Exception()')
    env = dict(os.environ, DOTNET_CLI_TELEMETRY_OPTOUT='1', DOTNET_NOLOGO='1', ADDY_TEST_PROFILE=profile)
    with tempfile.TemporaryDirectory(prefix='AddyStorage-') as tmp:
        root = Path(tmp)
        (root/'AddyData.cs').write_text(code, encoding='utf8')
        (root/'Program.cs').write_bytes(Path(__file__).with_name('Storage138.cs').read_bytes())
        (root/'NuGet.Config').write_text('<configuration><packageSources><clear/></packageSources></configuration>')
        (root/'Storage.csproj').write_text(
            '<Project Sdk="Microsoft.NET.Sdk"><PropertyGroup><OutputType>Exe</OutputType>'
            '<TargetFramework>net10.0</TargetFramework><Nullable>enable</Nullable>'
            '<UseAppHost>false</UseAppHost></PropertyGroup></Project>')
        subprocess.run(['dotnet', 'build', 'Storage.csproj', '-c', 'Release', '-v:q',
                        '--configfile', 'NuGet.Config', '--disable-build-servers'],
                       cwd=root, env=env, timeout=180, check=True)
        subprocess.run(['dotnet', 'bin/Release/net10.0/Storage.dll', version],
                       cwd=root, env=env, timeout=60, check=True)


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('--old', type=Path, default=ROOT.parent / 'v1.3.7')
    p.add_argument('--dict', type=Path, default=ROOT / 'build/bin')
    p.add_argument('--work', type=Path, default=ROOT / 'build/lab')
    p.add_argument('--reuse', action='store_true', help='use the last compiled pair')
    p.add_argument('--settings', action='store_true', help='also check both .NET 10 storage implementations')
    a = p.parse_args()
    a.work.mkdir(parents=True, exist_ok=True)
    old, new = (a.work / f'upgrade{v}.exe' for v in ('137', '138'))
    if not a.reuse:
        jobs = [build(root / 'src/ime_core', exe) for root, exe in [(a.old, old), (ROOT, new)]]
        if any([j.wait() for j in jobs]):
            raise SystemExit('could not compile upgrade test')
    with tempfile.TemporaryDirectory(prefix='AddyUpgrade-') as path:
        folder = Path(path) / 'AddyIME'
        subprocess.run([old.resolve(), a.old / 'dict', path], check=True)
        original = snapshot(folder)
        if not {'user_dict.tsv', 'cand_prefs.tsv', 'learning.tsv'}.issubset(original):
            raise SystemExit('old engine did not write all three files')
        subprocess.run([new.resolve(), a.dict, path], check=True)
        if snapshot(folder) != original:
            raise SystemExit('new engine modified profile files during replay')
        print('PASS existing profile files are byte-for-byte unchanged')
        if a.settings:
            app_storage('1.3.7', a.old, path)
            app_storage('1.3.8', ROOT, path)
            edited = snapshot(folder)
            if any(edited.get(name) != digest for name, digest in original.items() if name != 'user_dict.tsv'):
                raise SystemExit('settings writes altered preferences or learning')
            if set(edited) != set(original) | {'settings.json'}:
                raise SystemExit('unexpected file in test profile')
            subprocess.run([new.resolve(), a.dict, path, '--settings'], check=True)
            if snapshot(folder) != edited:
                raise SystemExit('profile changed on final load')
            print('PASS settings round trip, preferences and learning preserved')


if __name__ == '__main__':
    main()
