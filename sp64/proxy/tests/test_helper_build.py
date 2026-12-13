"""Plan A and plan B of the 360 false-positive plan (2026-12-10): sp64helper.exe has an identity, and it repeats.

    python -I sp64/proxy/tests/test_helper_build.py [--scratch <dir>]
    PYTEST_DISABLE_PLUGIN_AUTOLOAD=1 python -I -m pytest -q sp64/proxy/tests/test_helper_build.py

Why: 360 judged sp64helper.exe a virus, and every release repeated the alert because the EXE was a "three-nothing" binary
(no signature, no VERSIONINFO, no manifest) whose hash changed on every rebuild (Downloads/360璇姤涓庡垎鍙戞柟妗?md, sections
3-5). Plan A gives it the resources; plan B makes an unchanged helper produce the same bytes, so its cloud reputation is
not reset by a rebuild.

1. static   proxy/helper/sp64helper.rc names the .ico and the .manifest, carries the helper's own FILEVERSION and includes
            nothing (rc.exe then needs no include folder of any SDK or of the vendored VC9 tree, so every machine writes
            the same .res); the .ico holds the 16/32/48/64/128/256 frames at 32 bpp and the 256 one in PNG form; the
            manifest asks asInvoker and lists the Win7..11 supportedOS; build_proxy.py compiles the .rc with tc.find_rc(),
            links the .res, keeps /MANIFEST:NO, checks the three resources in the EXE and compiles the two helper objects
            through compile_all (the relative S_OBJNAME of issue 0115: an absolute /Fo path is what made two builds differ).
2. build    two builds into two different scratch folders: the same SHA-256 and size, the resources present (the build
            itself checks them) and imports still the four allowed DLLs. Skipped where clang-cl, lld-link or rc.exe is
            missing.
Outputs only under --scratch (default: a temporary folder, removed after a pass).
"""
import argparse
import re
import shutil
import struct
import sys
import tempfile
from pathlib import Path

HERE = Path(__file__).resolve().parent
REPO = HERE.parents[1]          # sp64
sys.path.insert(0, str(REPO / 'proxy'))
import build_proxy as bp  # noqa: E402
tc = bp.tc

HELPER = REPO / 'proxy' / 'helper'
RC = HELPER / 'sp64helper.rc'
ICO = HELPER / 'sp64helper.ico'
MANIFEST = HELPER / 'sp64helper.manifest'
SIZES = {16, 32, 48, 256}       # the ones Windows asks for; 24, 64 and 128 ride along


def ico_entries(path):
    """[(width, height, bpp, bytes, png)] of an .ico, in file order (0 means 256)."""
    d = path.read_bytes()
    n = struct.unpack_from('<H', d, 4)[0]
    out = []
    for i in range(n):
        w, h, _c, _r, _p, bpp, size, off = struct.unpack_from('<BBBBHHII', d, 6 + 16 * i)
        out.append((w or 256, h or 256, bpp, size, d[off:off + 4] == b'\x89PNG'))
    return out


def test_static_resources():
    rc = RC.read_text(encoding='utf-8')
    assert '1 ICON "sp64helper.ico"' in rc, 'the .rc does not name the icon as resource id 1'
    assert '1 24 "sp64helper.manifest"' in rc, 'the .rc does not name the manifest as RT_MANIFEST id 1'
    assert '1 VERSIONINFO' in rc and 'FILEVERSION ' in rc, 'the .rc has no version info block'
    assert not re.search(r'^\s*#\s*include\b', rc, re.M), \
        'the .rc includes a header: rc.exe then needs an include folder and the .res differs between machines'
    assert ICO.is_file() and MANIFEST.is_file(), 'the .ico or the .manifest of the .rc is missing'

    entries = ico_entries(ICO)
    sizes = {e[0] for e in entries}
    assert SIZES <= sizes, 'the .ico lacks a size Windows asks for: %s' % sorted(SIZES - sizes)
    assert all(e[2] == 32 for e in entries), 'a .ico frame is not 32 bpp: %s' % [(e[0], e[2]) for e in entries]
    assert [e[0] for e in entries if e[4]], 'the 256 frame is not PNG-encoded (Vista and later grow it that way)'

    man = MANIFEST.read_text(encoding='utf-8')
    assert 'level="asInvoker"' in man, 'the manifest does not ask for asInvoker'
    assert man.count('<supportedOS Id="{') >= 4, 'the manifest lists fewer than the Win7..11 supportedOS entries'


def test_static_build_wiring():
    src = (REPO / 'proxy' / 'build_proxy.py').read_text(encoding='utf-8')
    assert 'HELPER_RC = HERE / \'helper\' / \'sp64helper.rc\'' in src, 'build_proxy does not name the helper .rc'
    assert 'tc.find_rc()' in src, 'the .rc step does not take tc.find_rc()'
    assert "'/fo' + str(res)" in src, 'the .rc step does not write the .res into the build folder'
    assert '[lp(res)]' in src, 'the .res does not reach the link'
    assert "'/MANIFEST:NO'" in src, 'the link stopped passing /MANIFEST:NO (the .rc now owns the manifest resource)'
    assert 'check_helper_resources(' in src and 'compile_all(jobs, env, [(src, o, flags)' in src, \
        'the helper step lost the resource check or the compile_all path (relative S_OBJNAME, issue 0115)'
    assert bp.HELPER_RC == RC and bp.helper_version() == '1.0.0.0', \
        'build_proxy reads another .rc or another version (%r)' % bp.helper_version()


def toolchain_present():
    try:
        rc = tc.find_rc()
    except RuntimeError:
        return False
    return Path(tc.CLANG).is_file() and Path(tc.LLD_LINK).is_file() and Path(rc).is_file() and \
        (Path(tc.VENDORED_X86) / 'include' / 'vc9').is_dir()


def build_once(out, say=print):
    """One build_helper into <out>; returns its facts."""
    obj, bin_ = out / 'obj', out / 'bin'
    for p in (obj, bin_):
        p.mkdir(parents=True, exist_ok=True)
    env = bp.x64build.repro_env(tc.x86_env())
    repro = bp.x64build.repro_cl_args((bp.REPO, 'VPREPO'), (bp.REPO / 'interfaces', 'VPSRC'), (out, 'VPOUT'),
                                      (out / 'gen', 'VPGEN'))
    facts = bp.build_helper(env, obj, bin_, ['/O2', '/Oy-', '/DNDEBUG'], repro, 'release', 2)
    say('build %s: %s, %d bytes, sha256 %s' % (out, Path(facts['exe']).name, facts['size'], facts['sha256']))
    return facts


def run_builds(scratch, say=print):
    """Two builds into differently named folders: returns a list of (name, ok, detail)."""
    a = build_once(scratch / 'one', say)
    b = build_once(scratch / 'two', say)
    same = a['sha256'] == b['sha256']
    out = [
        ('two folders: the same size', a['size'] == b['size'], '%d / %d' % (a['size'], b['size'])),
        ('two folders: the same SHA-256 (plan B)', same, '%s / %s' % (a['sha256'][:16], b['sha256'][:16])),
        ('resources: version info, icon, manifest', all(a['resources'].values()), repr(a['resources'])),
        ('imports: only kernel32, user32, gdi32, shell32', set(a['imports']) <= bp.HELPER_IMPORTS, repr(a['imports'])),
        ('file version', a['file_version'] == '1.0.0.0', a['file_version']),
    ]
    for name, ok, detail in out:
        say(('ok   ' if ok else 'FAIL ') + name + ('  ' + detail if detail else ''))
    return out


def test_two_builds_repeat(tmp_path):
    if not toolchain_present():
        import pytest
        pytest.skip('no clang-cl, lld-link or rc.exe here')
    res = run_builds(tmp_path)
    assert all(ok for _, ok, _ in res), [n for n, ok, _ in res if not ok]


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('--scratch', type=Path)
    a = ap.parse_args()
    fails = 0
    for f in (test_static_resources, test_static_build_wiring):
        try:
            f()
            print('ok   ' + f.__name__)
        except AssertionError as e:
            print('FAIL %s: %s' % (f.__name__, e))
            fails += 1
    if toolchain_present():
        scratch = a.scratch or Path(tempfile.mkdtemp(prefix='sp64helper-b-'))
        scratch.mkdir(parents=True, exist_ok=True)
        fails += sum(1 for _, ok, _ in run_builds(scratch) if not ok)
        if not fails and not a.scratch:
            shutil.rmtree(scratch, ignore_errors=True)
    else:
        print('skip the two builds: no clang-cl, lld-link or rc.exe')
    print('test_helper_build: %s' % ('PASS' if not fails else 'FAIL (%d)' % fails))
    return 1 if fails else 0


if __name__ == '__main__':
    sys.exit(main())
