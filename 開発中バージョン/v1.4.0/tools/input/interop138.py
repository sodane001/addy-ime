"""Keep four test clients connected across two private engine restarts.

No Addy registration, tray, update check, MS-IME or local user profile.
All clients, dictionaries and servers are in a throwaway directory.
"""
import argparse
from concurrent.futures import ThreadPoolExecutor
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
import time
import uuid

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
from input import isolate_headers, LIBS

ROOT = HERE.parents[1]
NO_WINDOW = 0x08000000


def compile_app(job):
    bits, core, source, output, extra = job
    compiler = ('i686' if bits == 32 else 'x86_64') + '-w64-mingw32-g++'
    subprocess.run([compiler, '-std=c++17', '-O2', '-DUNICODE', '-D_UNICODE',
                    '-municode', '-static', '-I', core, source, '-o', output, *LIBS, *extra],
                   check=True, creationflags=NO_WINDOW)
    print('built', output.name, flush=True)


def prepare(work, old):
    servers, clients, jobs = [], [], []
    scope = 'AddyIME_Test_' + uuid.uuid4().hex
    for tag, path in [('137', old), ('138', ROOT)]:
        src, run = work / ('src'+tag), work / ('run'+tag)
        isolate_headers(path / 'src/ime_core', src, scope)
        run.mkdir()
        for file in (path/'dict').glob('*.bin'):
            target = run / file.name
            try:
                os.link(file, target)
            except OSError:
                shutil.copyfile(file, target)
        server = run / f'server{tag}.exe'
        servers.append(server)
        jobs.append((64, src, src / 'EngineServer.cpp', server, ['-mwindows', '-lgdi32', '-lpsapi']))
        for bits in (32, 64):
            client = run / f'client{tag}_{bits}.exe'
            clients.append(client)
            jobs.append((bits, src, HERE / 'interop138.cpp', client, []))
    with ThreadPoolExecutor(2) as pool:
        list(pool.map(compile_app, jobs))
    return servers, clients


def stop(child):
    if child.poll() is None:
        child.terminate()
    child.wait(timeout=15)


def run(work, servers, clients, count):
    data = work / 'data'
    data.mkdir()
    env = dict(os.environ, ADDY_DATA=str(data), ADDY_TUNE='')
    shared = dict(cwd=work, env=env, creationflags=NO_WINDOW)
    workers = []
    try:
        for i, exe in enumerate(clients):
            workers.append(subprocess.Popen([exe, str(i), str(count)], **shared, stdout=subprocess.PIPE,
                                            stderr=subprocess.PIPE, text=True))
        for phase, server in enumerate([*servers, servers[-1]]):
            engine = subprocess.Popen([server], **shared)
            try:
                (work/f'phase-{phase}').touch()
                pending = set(range(len(workers)))
                deadline = time.monotonic() + 90
                while pending:
                    pending = {i for i in pending if not (work/f'done-{phase}-{i}').is_file()}
                    if time.monotonic() > deadline or engine.poll() is not None:
                        raise RuntimeError(f'phase {phase} stalled: engine={engine.returncode} missing={pending}')
                    for i in list(pending):
                        if workers[i].poll() is not None and not (work/f'done-{phase}-{i}').is_file():
                            out, err = workers[i].communicate()
                            raise RuntimeError((clients[i].name, workers[i].returncode, out, err))
                    time.sleep(0.02)
                print(f'PASS phase {phase} {server.name} {len(workers)} clients {count*5*len(workers)} checks',
                      flush=True)
            finally:
                stop(engine)
        for exe, worker in zip(clients, workers, strict=True):
            out, err = worker.communicate(timeout=15)
            if worker.returncode or err or out.count('errors=0 local=0') != 3:
                raise RuntimeError((exe.name, worker.returncode, out, err))
            print('PASS', exe.name, '3 phases, no fallback')
        if any(f.is_file() for f in data.rglob('*')):
            raise RuntimeError('unexpected test-profile write')
        print(f'PASS {3*len(workers)*count*5} checks, no personal files written')
    finally:
        for worker in workers:
            stop(worker)


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--old', type=Path, default=ROOT.parent / 'v1.3.7')
    parser.add_argument('--iterations', type=int, default=512)
    args = parser.parse_args()
    if not 1 <= args.iterations <= 5000:
        parser.error('expected 1 to 5000 iterations')
    with tempfile.TemporaryDirectory(prefix='AddyInterop-') as tmp:
        folder = Path(tmp)
        run(folder, *prepare(folder, args.old.resolve()), args.iterations)
