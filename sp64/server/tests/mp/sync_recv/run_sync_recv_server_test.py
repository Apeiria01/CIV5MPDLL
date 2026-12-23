"""Ticket 5439 (epic 5393 T7b): host test of the server's half of the sync check receive path (form A), no game, no DLL (about 10 s).

  C5_JOB_OWNER=<you> python -I perf/quietlock/quietlock.py run -- python -I -X utf8 server/tests/mp/sync_recv/run_sync_recv_server_test.py [--asan] [--out DIR]

Compiles server/tests/mp/sync_recv/sync_recv_server_test.cpp with server/src/remote/srv_remote_sync.cpp and
/DSRV_SYNC_SEND_OFFLINE (the receive core and its wire without the DLL's headers or the runtime) and ipc's marshal.cpp:
  default  clang-cl x64, the server's toolchain (tools/x64-dll/build.py), /W3 /WX /O2, run, and run with --expect-fail
           (its own failure path: exit 1, one FAIL line)
  --asan   in addition MSVC cl x64 with /fsanitize=address, after a canary (one byte written past a heap block) that
           must be reported, else the run fails ("ASan not active"); COMMON rule 9.
What it checks (RunRecv on a stand-in variable list of three value types): a recorded payload compared equal entry by
entry, the consumed bytes and indexes covering it exactly; one differing variable with its text; the apply taking the
sender's value, then equal; an index >= N answered as a different list with nothing run after it; a payload cut short
(in a value, and 2 bytes where an index belongs), an unknown op and an empty payload refused with the reason the server
ends the game with (SrvRemote::ReportAndExit, D118); the requests decoded and refused (no magic, unknown op, cut short,
bytes left over, over 1 MiB) and the answers word by word (the wire proxy_sync_archive.h decodes). Each binary runs
under shell/tools/memcap.py (2048 MB). Exit 0 when every build passes every check; 1 when a check or the canary fails;
2 when a build fails. Default --out: a new temporary folder. Pattern: server/tests/mp/sync_send (ticket 5438).
"""
import argparse
import importlib.util
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

HERE = Path(__file__).resolve().parent
REPO = HERE.parents[3]
INCLUDES = [REPO / 'server' / 'src' / 'remote', REPO / 'ipc' / 'include']
SOURCES = [HERE / 'sync_recv_server_test.cpp', REPO / 'server' / 'src' / 'remote' / 'srv_remote_sync.cpp',
           REPO / 'ipc' / 'src' / 'marshal.cpp']
DEFINES = ['/DSRV_SYNC_SEND_OFFLINE', '/D_CRT_SECURE_NO_WARNINGS', '/DWIN32_LEAN_AND_MEAN', '/DNOMINMAX']


def load(name, path):
    spec = importlib.util.spec_from_file_location(name, path)
    mod = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(mod)
    return mod


def run_both(bt, exe, env, out, name, results):
    """The run (every check passes) and the --expect-fail run (exit 1, exactly one failure)."""
    rc, text = bt.run(exe, env, out)
    print(text.rstrip())
    results.append((name, rc == 0 and ' 0 failed' in text and 'AddressSanitizer' not in text))
    cp = subprocess.run([str(exe), '--expect-fail'], capture_output=True, text=True, errors='replace', cwd=str(out),
                        env=env, timeout=600)
    t2 = cp.stdout + cp.stderr
    ok2 = cp.returncode == 1 and ' 1 failed' in t2 and t2.count('FAIL line') == 1
    print('%s --expect-fail: exit %d, %s' % (name, cp.returncode, 'one FAIL line' if ok2 else t2[-600:]))
    results.append((name + ' (negative, --expect-fail)', ok2))


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('--asan', action='store_true', help='also an MSVC /fsanitize=address build (x64)')
    ap.add_argument('--out', type=Path, help='build folder (default: a new temporary folder)')
    a = ap.parse_args()
    sys.path.insert(0, str(REPO / 'perf' / 'quietlock'))
    try:
        import gate
        gate.require('the sync check receive host test (server/tests/mp/sync_recv/run_sync_recv_server_test.py)', None)
    except ImportError:
        print('run_sync_recv_server_test: warning: perf/quietlock/gate.py not found; going on', file=sys.stderr)
    bt = load('run_budget_test', REPO / 'server' / 'tests' / 'budget' / 'run_budget_test.py')
    out = (a.out or Path(tempfile.mkdtemp(prefix='sync-recv-test-'))).resolve()
    out.mkdir(parents=True, exist_ok=True)
    inc = [f'/I{p}' for p in INCLUDES]
    srcs = [str(s) for s in SOURCES]
    results = []

    x64build = bt.load_x64build()
    env = x64build.load_vcvars_env(lambda m, echo=True: print(m, flush=True), out / 'vcvars-env.json')
    exe = out / 'sync_recv_server_test_clang_x64.exe'
    cmd = [str(x64build.CLANG_CL), '-m64', '/nologo', '/MD', '/EHsc', '/std:c++14', '/W3', '/WX', '/O2', '/Zi',
           '-fuse-ld=lld'] + DEFINES + inc + [f'/Fe{exe}', f'/Fo{out}\\'] + srcs + ['/link', 'kernel32.lib']
    if not bt.compile_(cmd, env, out, 'clang-cl x64'):
        return 2
    run_both(bt, exe, env, out, 'clang-cl x64', results)

    if a.asan:
        (out / 'asan_canary.cpp').write_text(bt.CANARY, encoding='ascii')
        venv = bt.vcvars_env('x64')
        cl = shutil.which('cl', path=venv.get('PATH', venv.get('Path', '')))
        if not cl:
            print('run_sync_recv_server_test: cl.exe not found in the vcvarsall x64 PATH')
            return 2
        canary = out / 'asan_canary_x64.exe'
        if not bt.compile_([cl, '/nologo', '/Zi', '/Od', '/fsanitize=address', str(out / 'asan_canary.cpp'),
                            f'/Fe{canary}', f'/Fo{out}\\', f'/Fd{canary}.pdb'], venv, out, 'canary x64'):
            return 2
        crc, ctext = bt.run(canary, venv, out)
        if crc == 0 or 'heap-buffer-overflow' not in ctext:
            print(ctext[-2000:])
            print(f'run_sync_recv_server_test: FAIL: ASan not active on x64 (canary exit {crc})')
            return 1
        print(f'run_sync_recv_server_test: x64 canary caught (exit {crc}, heap-buffer-overflow reported)')
        exe = out / 'sync_recv_server_test_asan_x64.exe'
        cmd = [cl, '/nologo', '/EHsc', '/W4', '/WX', '/wd4127', '/Zi', '/Oy-', '/fsanitize=address'] + DEFINES + inc + \
            srcs + [f'/Fe{exe}', f'/Fo{out}\\', f'/Fd{exe}.pdb', '/link', 'kernel32.lib']
        if not bt.compile_(cmd, venv, out, 'MSVC ASan x64'):
            return 2
        run_both(bt, exe, venv, out, 'MSVC ASan x64', results)

    for name, ok in results:
        print(f'run_sync_recv_server_test: {name}: {"PASS" if ok else "FAIL"}')
    return 0 if all(ok for _, ok in results) else 1


if __name__ == '__main__':
    sys.exit(main())
