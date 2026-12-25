"""Offline test of the send half of the multiplayer sync checks (ticket 5438, epic 5393 T7a; design note
research/07-architecture-decisions/design-2026-12-08-mp-real-sync-checks.md 3.2): the server's bodies of the four
ICvEngineUtility1::send{Unit,Plot,City,Player}SyncCheck (server/src/remote/srv_remote_sync.cpp, behind server.cfg
mp_sync_send, default 0) and the proxy's hooks (proxy/src/proxy_sync_send.cpp), which hand the EXE's own send an
FMemoryStream look-alike and a VC9 vector of string pairs. No game is started; nothing of the EXE is read (D83): what the
EXE reads is research/03-dll-engine-boundary/sync-archives-multiplayer.md 3.2. Every run is on a hidden desktop
(COMMON rule 14); every report goes under --scratch (VPPROXY_TEST_CONFIG_INI), never into the real Documents folder.

    python -I proxy/tests/sync/test_sync_send.py --scratch <dir> --src <the DLL source the build used>
        [--build <server/build_server.py --out>] [--lua-dir DIR] [--no-asan] [--only CASE] [-v]

1. static   the look-alike's virtual order and fields (proxy_sync_send.h class Stream) against FDataStream.h and
            FMemoryStream.h in --src, name by name; the limits the proxy and the server share are equal; with --build:
            the build's generated proxy has no loud default for EngHook_ICvEngineUtility4_send*SyncCheck (the four are
            the hand-written hooks), and the generated server keeps RemoteGen's loud default (what the switch-off path
            calls).
2. core     sync_send_unit.cpp + proxy_sync_send.cpp (VP_SYNC_SEND_OFFLINE) + ipc marshal.cpp with the proxy's
            toolchain (clang-cl -m32, VC9 headers): run, and run with --expect-fail (exit 1, one FAIL line).
3. asan     the same under MSVC /fsanitize=address (x86), with a canary that must be caught (COMMON rule 9).
4. standin  (needs --build) sync_send_standin.cpp loads the BUILT proxy as the EXE does, boots the real server and hands
            it a fake engine utility; in SetDLLIFace(NULL) the server's test trigger (VP_SERVER_TEST_SYNC_SEND) sends:
            on-all       mp_sync_send=1: six checks (player, city, unit, plot, player with two call-stack pairs, a city of
                         exactly 1 MiB) reach the fake's four slots with every word the EXE reads right (the stream's +0x14
                         and GetEOF, the vector's +4/+8 and its pairs), the other words as FMemoryStream.h lays them out,
                         the bytes' FNV-1a, the stream's vtable inside the proxy's image; exit code 0.
            off-all      no mp_sync_send (default 0): the same trigger; nothing reaches the fake; the server's log names the
                         four sends as unserved (the generated loud default, as before this ticket); exit code 0.
            on-empty, on-big, on-missing, on-malformed (negative): an empty stream, a stream of 1 MiB + 1, an engine
                         object the proxy does not know, a payload with a pair count it does not carry: nothing reaches the
                         fake; the server ends through SrvRemote::ReportAndExit (D118) with its reason, the proxy writes the
                         report and ends with exit code 3; the server is gone.
Exit code 0 when every check passes (a skipped part counts as a failure: --no-asan or no --build gives exit 1).
Outputs only under --scratch. Python 3 standard library only. Hand-written 2026-12-10 (GPL-3.0-or-later), after
proxy/tests/sync_archive/test_sync_archive.py and proxy/tests/sound_exec/test_sound_exec.py.
"""
import argparse
import ctypes
import os
import re
import shutil
import subprocess
import sys
import time
from pathlib import Path

HERE = Path(__file__).resolve().parent
REPO = HERE.parents[2]
sys.path.insert(0, str(REPO / 'proxy' / 'tools'))
import test_proxy_rt as rt  # noqa: E402  (toolchain build, layouts, hidden desktops, OnDesktop, report folders)
import test_proxy_pack as tp  # noqa: E402  (pack.py: the DLL pack of a pack=1 layout)

SRC = REPO / 'proxy' / 'src'
IPC = REPO / 'ipc'
SERVER_SYNC = REPO / 'server' / 'src' / 'remote' / 'srv_remote_sync.h'
# The proxy's one STL setting (proxy/build_proxy.py STL_SETTING, ticket 0609), the layout of the vector and the strings
# the EXE reads: the stand-in and the core test are built with it as the proxy is.
STL = ['/D_SECURE_SCL=0', '/D_HAS_ITERATOR_DEBUGGING=0']
UNIT_SRCS = [HERE / 'sync_send_unit.cpp', SRC / 'proxy_sync_send.cpp', IPC / 'src' / 'marshal.cpp']
RESULTS = []
SKIPPED = []
VERBOSE = False
DESKS = {}
_k32 = ctypes.WinDLL('kernel32', use_last_error=True)

# The test trigger's checks, in the order the server sends them (srv_remote_sync.cpp MaybeTest, case "all"):
# (kind, player, a, b, size, seed, pairs). a = the unit or city id or the plot's x; b = the plot's y.
ALL = [
    ('player', 3, 0, 0, 37, 1, []),
    ('city', 1, 8193, 0, 1, 2, []),
    ('unit', 2, 16385, 0, 300, 3, []),
    ('plot', 0, 12, 34, 4, 4, []),
    ('player', 5, 0, 0, 16, 5, [('CvPlayer::m_iGold', 'stack0'), ('CvPlayer::m_iScore', 'stack1')]),
    ('city', 1, 7, 0, 1048576, 6, []),
]
SENDS = ['sendUnitSyncCheck', 'sendPlotSyncCheck', 'sendCitySyncCheck', 'sendPlayerSyncCheck']
# The model's keys of the four (proxy/model/policy-table.tsv; the generated code's comments and loud defaults use them)
KEYS = {
    'sendUnitSyncCheck': 'ICvEngineUtility1::sendUnitSyncCheck(PlayerTypes, int, FMemoryStream &, const std::vector<std::pair<std::string, std::string>> &) const',
    'sendPlotSyncCheck': 'ICvEngineUtility1::sendPlotSyncCheck(PlayerTypes, short, short, FMemoryStream &, const std::vector<std::pair<std::string, std::string>> &) const',
    'sendCitySyncCheck': 'ICvEngineUtility1::sendCitySyncCheck(PlayerTypes, int, FMemoryStream &, const std::vector<std::pair<std::string, std::string>> &) const',
    'sendPlayerSyncCheck': 'ICvEngineUtility1::sendPlayerSyncCheck(PlayerTypes, FMemoryStream &, const std::vector<std::pair<std::string, std::string>> &) const',
}
# Negative cases: (case, the trigger, words the server's reason must carry)
NEGATIVE = [
    ('on-empty', 'empty', 'empty stream'),
    ('on-big', 'big', 'over the limit of 1048576 bytes'),
    ('on-missing', 'missing', 'the proxy refused it'),
    ('on-malformed', 'malformed', 'the proxy refused it'),
]


def check(name, ok, detail=''):
    RESULTS.append((name, bool(ok)))
    print(('ok   ' if ok else 'FAIL ') + name + (('  [' + str(detail) + ']') if (detail and (VERBOSE or not ok)) else ''))
    return ok


def skipped(name):
    SKIPPED.append(name)
    print('SKIP ' + name + ' (a skipped part counts as a failure)')


def pattern(n, seed):
    return bytes(((i * 131 + seed * 17) & 0xFF) for i in range(n))


def fnv(b):
    h = 2166136261
    for c in b:
        h = ((h ^ c) * 16777619) & 0xFFFFFFFF
    return h


def text(p):
    return rt.text(p)


# ---------------------------------------------------------------------------------------------------- 1. static
def virtuals(path, cls):
    """The names of the virtual methods declared in class `cls` of header `path`, in order (comments stripped)."""
    t = text(path)
    t = re.sub(r'/\*.*?\*/', ' ', t, flags=re.S)
    t = re.sub(r'//[^\n]*', ' ', t)
    m = re.search(r'\bclass\s+' + re.escape(cls) + r'\b[^{;]*\{', t)
    if not m:
        return None
    depth, i = 1, m.end()
    while i < len(t) and depth:
        depth += {'{': 1, '}': -1}.get(t[i], 0)
        i += 1
    body = t[m.end():i]
    return [re.sub(r'^~\w+', '~', v) for v in re.findall(r'\bvirtual\b[^;(]*?(~?\w+)\s*\(', body)]


FIELD_DECL = re.compile(r'^\s*(?!return\b)(?:[\w:]+[\s*]+)+(m_\w+)(?:\s*,\s*(m_\w+))?\s*;', re.M)


def fields(path, cls):
    """The data members (m_*) declared in class `cls` of header `path`, in order (declaration lines only)."""
    t = text(path)
    t = re.sub(r'/\*.*?\*/', ' ', t, flags=re.S)
    t = re.sub(r'//[^\n]*', ' ', t)
    m = re.search(r'\bclass\s+' + re.escape(cls) + r'\b[^{;]*\{', t)
    if not m:
        return None
    depth, i = 1, m.end()
    while i < len(t) and depth:
        depth += {'{': 1, '}': -1}.get(t[i], 0)
        i += 1
    body = t[m.end():i]
    return [f for mm in FIELD_DECL.finditer(body) for f in mm.groups() if f]


def test_static(src, build_dir):
    fw = Path(src) / 'FirePlace' / 'include' / 'FireWorks'
    base = virtuals(fw / 'FDataStream.h', 'FDataStream')
    mem = virtuals(fw / 'FMemoryStream.h', 'FMemoryStream')
    ours = virtuals(SRC / 'proxy_sync_send.h', 'Stream')
    ok = check('static: FDataStream.h and FMemoryStream.h read from --src', base and mem, str(fw))
    if ok:
        # MSVC: the base's slots in its order; a derived class's new virtuals follow (its overrides keep the base slot)
        want = list(base) + [v for v in mem if v not in base]
        check('static: Stream\'s virtual order is FDataStream\'s, then FMemoryStream\'s new Init and Uninit (%d slots)'
              % len(want), ours == want, 'ours %s; headers %s' % (ours, want))
        print('    slot order: ' + ', '.join('+0x%02X %s' % (4 * i, v) for i, v in enumerate(want)))
        check('static: GetEOF is the slot at +0x30 (the one the EXE\'s send calls)', want.index('GetEOF') * 4 == 0x30,
              want)
        f_want = (fields(fw / 'FDataStream.h', 'FDataStream') or []) + (fields(fw / 'FMemoryStream.h', 'FMemoryStream') or [])
        f_ours = fields(SRC / 'proxy_sync_send.h', 'Stream')
        print('    fields: ' + ', '.join(f_want))
        check('static: Stream\'s fields are FDataStream\'s then FMemoryStream\'s, by name and order', f_ours == f_want,
              'ours %s; headers %s' % (f_ours, f_want))
    hp = text(SRC / 'proxy_sync_send.h')
    sv = text(SERVER_SYNC)
    for name in ('kMaxBytes', 'kMaxCallStacks'):
        a = re.search(r'\b%s\s*=\s*(\d+)u?;' % name, hp)
        b = re.search(r'\b%s\s*=\s*(\d+)u?;' % name, sv)
        check('static: %s is the same in the proxy and the server (%s)' % (name, a.group(1) if a else '?'),
              a and b and a.group(1) == b.group(1), '%s / %s' % (a and a.group(0), b and b.group(0)))
    if build_dir is None:
        skipped('static: the build\'s generated code (no --build)')
        return
    pdef = text(build_dir / 'gen' / 'proxy' / 'proxy_hook_defaults.gen.cpp')
    pdis = text(build_dir / 'gen' / 'proxy' / 'proxy_engdispatch.gen.cpp')
    sdef = '\n'.join(text(p) for p in sorted((build_dir / 'gen' / 'server').glob('server_remote_*.gen.cpp')))
    for s in SENDS:
        # the generator dispatches the engine utility's methods by its most derived interface, ICvEngineUtility4
        check('static: EngHook_ICvEngineUtility4_%s is hand-written: the generated dispatch calls it, and no loud default '
              'for it is generated' % s,
              pdef and pdis and ('EngHook_ICvEngineUtility4_%s(' % s) not in pdef and
              ('return EngHook_ICvEngineUtility4_%s(self, args, ret, ch);' % s) in pdis,
              'proxy_hook_defaults.gen.cpp / proxy_engdispatch.gen.cpp')
        check('static: RemoteGen_ICvEngineUtility4::%s keeps its loud default (the switch-off path)' % s,
              re.search(r'RemoteGen_ICvEngineUtility4::%s\([^)]*\)[^{]*\{[^}]*SrvRt::Unserved' % s, sdef, re.S) is not None,
              'server_remote_*.gen.cpp')


# ---------------------------------------------------------------------------------------------------- 2./3. core
def run_unit(argv, label, cwd, env=None, expect_fail=False):
    cp = subprocess.run([str(a) for a in argv] + (['--expect-fail'] if expect_fail else []) + (['-v'] if VERBOSE else []),
                        capture_output=True, text=True, errors='replace', cwd=str(cwd), env=env, timeout=600)
    out = cp.stdout + cp.stderr
    m = re.search(r'sync_send_unit: (\d+)/(\d+) checks passed', out)
    if expect_fail:
        return check('%s (negative, --expect-fail): exit code 1, one FAIL line, the summary one short' % label,
                     cp.returncode == 1 and m and int(m.group(2)) - int(m.group(1)) == 1 and out.count('FAIL line') == 1,
                     'exit %d; %s' % (cp.returncode, out[-1500:]))
    for ln in out.splitlines():
        if ln.startswith('FAIL') or VERBOSE:
            print('    ' + ln)
    return check('%s: %s' % (label, m.group(0) if m else 'no summary line (exit %d)' % cp.returncode),
                 cp.returncode == 0 and m and m.group(1) == m.group(2) and 'AddressSanitizer' not in out, out[-2000:])


def test_core(s):
    d = s / 'core'
    d.mkdir(parents=True, exist_ok=True)
    exe = d / 'sync_send_unit.exe'
    if not check('core: built with the proxy\'s toolchain (clang-cl -m32, VC9 headers)',
                 rt.build(exe, UNIT_SRCS, STL + ['/DVP_SYNC_SEND_OFFLINE', '/I' + str(IPC / 'include')])):
        return
    run_unit([exe], 'core', d)
    run_unit([exe], 'core', d, expect_fail=True)


def test_asan(s):
    env = rt.vcvars_env('x86')
    if not check('asan: vcvarsall x86', env is not None):
        return
    cl = shutil.which('cl', path=env.get('PATH', env.get('Path', '')))
    if not check('asan: cl.exe found', cl is not None):
        return
    d = s / 'asan'
    d.mkdir(parents=True, exist_ok=True)
    (d / 'canary.cpp').write_text('#include <stdio.h>\n#include <stdlib.h>\nint main() { char* volatile p = (char*)malloc(16);'
                                  ' p[16] = 1; printf("canary NOT caught\\n"); free(p); return 0; }\n', encoding='ascii')
    flags = ['/nologo', '/EHsc', '/W3', '/Zi', '/Oy-', '/fsanitize=address', '/D_CRT_SECURE_NO_WARNINGS', '/DVP_SYNC_SEND_OFFLINE',
             '/I' + str(SRC), '/I' + str(IPC / 'include')]
    for exe, srcs, fl in (('canary.exe', [d / 'canary.cpp'], ['/nologo', '/Zi', '/Od', '/fsanitize=address']),
                          ('sync_send_unit.exe', UNIT_SRCS, flags)):
        cp = subprocess.run([cl] + fl + [str(x) for x in srcs] + ['/Fe' + str(d / exe), '/Fo' + str(d) + '\\',
                                                                  '/Fd' + str(d / (exe + '.pdb'))],
                            cwd=str(d), env=env, capture_output=True, text=True, errors='replace')
        if not check('asan: %s compiled with MSVC /fsanitize=address (x86)' % exe, cp.returncode == 0,
                     (cp.stdout + cp.stderr)[-2000:]):
            return
    memcap = [sys.executable, '-I', str(REPO / 'shell' / 'tools' / 'memcap.py'), '--mb', '2048', '--']
    cp = subprocess.run(memcap + [str(d / 'canary.exe')], cwd=str(d), env=env, capture_output=True, text=True,
                        errors='replace')
    check('asan (negative): the canary\'s heap-buffer-overflow is reported (ASan active)',
          cp.returncode != 0 and 'heap-buffer-overflow' in cp.stdout + cp.stderr, (cp.stdout + cp.stderr)[-800:])
    run_unit(memcap + [d / 'sync_send_unit.exe'], 'core, asan', d, env=env)


# ---------------------------------------------------------------------------------------------------- 4. standin
def desk():
    return DESKS.setdefault('d', rt.desktops.HiddenDesktop('C5T5438'))


def gone(pid, seconds):
    h = _k32.OpenProcess(0x00100000, False, pid)   # SYNCHRONIZE
    if not h:
        return True
    try:
        return _k32.WaitForSingleObject(h, int(seconds * 1000)) == 0
    finally:
        _k32.CloseHandle(h)


def engine_slots():
    """The x86 slots of the four sends and of SetDLLIFace's argument type, from the model (proxy/model/policy-table.tsv)."""
    slots = {}
    for ln in text(REPO / 'proxy' / 'model' / 'policy-table.tsv').splitlines():
        c = ln.split('\t')
        if len(c) > 5 and c[0] == 'dll_to_engine' and c[1] == 'ICvEngineUtility1' and c[2] in SENDS:
            slots[c[2]] = int(c[4])
    return slots


EXE_LINE = re.compile(r'^exe: send (\w+) player=(-?\d+) a=(-?\d+) b=(-?\d+) words=([0-9A-F,]+) eof=(\d+) fnv=([0-9A-F]{8}) '
                      r'vec=([0-9A-F,]+) pairs=(\d+) pairsize=(\d+)(.*)$', re.M)


def check_sends(case, out):
    """Every exe: line of on-all against ALL: the words the EXE reads and the rest of FMemoryStream.h's layout."""
    img = re.search(r'standin: proxy image ([0-9A-F]{8}) size ([0-9A-F]{8})', out)
    base, size = (int(img.group(1), 16), int(img.group(2), 16)) if img else (0, 0)
    lines = EXE_LINE.findall(out)
    check('%s: six sends reached the fake engine utility, in the order sent' % case,
          [ln[0] for ln in lines] == [a[0] for a in ALL], [ln[0] for ln in lines])
    vptrs = set()
    for i, (want, got) in enumerate(zip(ALL, lines)):
        kind, player, a, b, n, seed, pairs = want
        g_kind, g_player, g_a, g_b, words, eof, h, vec, g_pairs, pairsize, rest = got
        w = [int(x, 16) for x in words.split(',')]
        v = [int(x, 16) for x in vec.split(',')]
        start = w[5]
        vptrs.add(w[0])
        label = '%s: send %d (%s, %d bytes)' % (case, i + 1, kind, n)
        check(label + ': the ids (player, id or x/y)', (int(g_player), int(g_a), int(g_b)) == (player, a, b),
              (g_player, g_a, g_b))
        check(label + ': +0x14 (GetBuf) the bytes, GetEOF (+0x30) the size, FNV-1a of the bytes',
              start != 0 and int(eof) == n and int(h, 16) == fnv(pattern(n, seed)),
              'start %08X eof %s fnv %s want %08X' % (start, eof, h, fnv(pattern(n, seed))))
        check(label + ': the other words as FMemoryStream.h: +4 0, +8 1 (little endian), +0x0C/+0x10 0, +0x18 = start, '
              '+0x1C = +0x20 = start + size, +0x24 0, +0x28/+0x2C 0',
              (w[1] & 0xFF) == 0 and w[2] == 1 and w[3] == 0 and w[4] == 0 and w[6] == start and w[7] == start + n and
              w[8] == start + n and (w[9] & 0xFFFF) == 0 and w[10] == 0 and w[11] == 0, words)
        check(label + ': the stream\'s vtable lies in the proxy\'s image (an object of the proxy, D228)',
              base and base <= w[0] < base + size, '%08X not in %08X+%08X' % (w[0], base, size))
        if pairs:
            got_pairs = re.findall(r'\[([^|\]]*)\|([^\]]*)\]', rest)
            check(label + ': the vector: +4/+8 span %d pairs of 0x38 bytes, the pairs in order' % len(pairs),
                  int(pairsize) == 0x38 and v[2] - v[1] == 0x38 * len(pairs) and v[3] >= v[2] and int(g_pairs) == len(pairs)
                  and [tuple(p) for p in got_pairs] == pairs, '%s %s %s' % (vec, g_pairs, got_pairs))
        else:
            check(label + ': the vector is empty: first (+4) = last (+8)', v[1] == v[2] and int(g_pairs) == 0, vec)
    check('%s: one look-alike class: the same vtable pointer for every send' % case, len(vptrs) == 1, vptrs)


def make_pack(s, build_dir):
    """A DLL pack of <build>/bin (pack.py) with a stand-in 32-bit DLL, as proxy/tools/test_proxy_session.py makes it:
    pack=1 is the shipped layout, whose failure route writes the report when the server ends (with pack=0 the proxy
    writes none). Returns (the pack folder, the stand-in 32-bit DLL) or None."""
    fb = s / 'fallback' / 'CvGameCore_Expansion2_x86.dll'
    fb.parent.mkdir(parents=True, exist_ok=True)
    if not check('pack: stand-in 32-bit DLL built (proxy/tools/rt_tests/fallback.cpp)',
                 rt.build(fb, [rt.RT / 'fallback.cpp'], ['/LD'])):
        return None
    good = s / 'packs' / 'good'
    tagdll = s / 'packs' / 'tag-x86.dll'
    tp.fake_pe(tagdll, 0x14C, 'stands for the tag DLL')
    rc, txt = tp.make_pack(build_dir, good, tagdll, ['--test-x86-dll', fb, '--test-x86-origin', 'the stand-in'])
    if not check('pack: a pack of <build>/bin for the stand-in 32-bit DLL made by pack.py', rc == 0, txt[-600:]):
        return None
    return good / 'vp64pack', fb


def run_case(s, build_dir, exe, lua_dir, case, trigger, on, pack, why=None):
    slots = engine_slots()
    set_slot = rt.slot_of(build_dir, 'ICvGameContext1::SetDLLIFace(ICvEngineUtility1 *)')
    if not check('%s: the slots of SetDLLIFace and the four sends found' % case,
                 set_slot is not None and len(slots) == 4, '%s %s' % (set_slot, slots)):
        return
    proxy = build_dir / 'proxy' / 'bin' / 'CvGameCore_Expansion2.dll'
    ini = 'mode=on\npack=1\n'
    if on:
        extra = s / ('cfg-extra-%s.txt' % case)
        extra.write_text('mp_sync_send=1\n', encoding='ascii')
        ini += 'server_cfg_extra=%s\n' % extra
    d = rt.layout(s, 'case-' + case, proxy, build_dir, ini=ini, vp64=False)
    shutil.copytree(pack[0], d / 'VP64')
    shutil.copy2(pack[1], d / 'CvGameCore_Expansion2_x86.dll')
    cfg = rt.test_config(s, 'ss-' + case)
    env = {k: v for k, v in os.environ.items() if k not in ('VPPROXY_INI', 'VP_SERVER_TEST_SYNC_SEND')}
    env['VP64_OPTIONS'] = str(s / 'VP64Options.ini')   # never the real Documents\My Games
    env['VPPROXY_TEST_CONFIG_INI'] = str(cfg)           # the reports root under --scratch
    env['VP_SERVER_TEST_SYNC_SEND'] = trigger
    out_file = s / ('standin-%s.txt' % case)
    t0 = time.perf_counter()
    p = rt.OnDesktop(desk().name, [exe, d / 'CvGameCore_Expansion2.dll', lua_dir, set_slot, slots['sendUnitSyncCheck'],
                                   slots['sendPlotSyncCheck'], slots['sendCitySyncCheck'], slots['sendPlayerSyncCheck']],
                     env, out_file, cwd=exe.parent, detached=True)
    rc = p.wait(180)
    rc = -1 if rc is None else rc
    out = p.text()
    took = time.perf_counter() - t0
    if VERBOSE:
        print('    ' + out.replace('\n', '\n    '))
    log = rt.newest_log(d / 'VP64' / 'run')
    lt = text(log)
    st = text(log.parent / 'server.log') if log else ''
    if log and not st:
        st = '\n'.join(text(q) for q in log.parent.glob('server*.log'))
    reps = sorted(q for q in (Path(cfg).parent / 'VP64' / 'reports').glob('*') if q.is_dir())
    rep = text(reps[0] / 'report.txt') if len(reps) == 1 else ''
    print('    %s: exit code %s in %.1f s' % (case, rc, took))
    check('%s: the server ran the test trigger (VP_SERVER_TEST_SYNC_SEND=%s)' % (case, trigger),
          ('TEST (VP_SERVER_TEST_SYNC_SEND=%s)' % trigger) in st, st[-1500:])
    check('%s: no unexpected slot of the engine utility was called' % case, "engine utility's slot" not in out,
          out[-600:])
    if case == 'on-all':
        check('%s: exit code 0 after an orderly shutdown' % case, rc == 0 and 'standin: done: 6 send call(s)' in out,
              'rc %s: %s' % (rc, out[-600:]))
        check_sends(case, out)
        for k in ('player', 'city', 'unit', 'plot'):
            check('%s: one vpproxy.log line for the first %s check handed to the EXE' % (case, k),
                  len(re.findall(r'multiplayer: the first %s sync check' % k, lt)) == 1, lt[-1500:])
        check('%s: no UNIMPLEMENTED line for the sends; no loud line of the look-alike (the EXE side read only +0x14 '
              'and GetEOF)' % case, 'UNIMPLEMENTED ICvEngineUtility1::send' not in lt and
              'LOUD: the sync check stream look-alike' not in lt,
              lt[-1500:])
        check('%s: the server served the sends (its mp_sync_send=1 line; no UNSERVED line for them)' % case,
              'multiplayer: sync check sends served (server.cfg mp_sync_send=1' in st and
              not re.search(r'UNSERVED[^\n]*SyncCheck', st), st[-1500:])
    elif case == 'off-all':
        check('%s: exit code 0 and NOTHING reached the fake (the four stay unserved with the switch off)' % case,
              rc == 0 and 'standin: done: 0 send call(s)' in out and not EXE_LINE.search(out), 'rc %s: %s' % (rc, out[-600:]))
        for sname in SENDS:
            check('%s: the server names %s as unserved (the generated loud default)' % (case, sname),
                  re.search(r'(?i)unserved[^\n]*%s' % re.escape(sname), st) is not None, st[-1500:])
        check('%s: the proxy\'s hooks never ran (no first-check line)' % case, 'multiplayer: the first' not in lt, lt[-800:])
    else:
        check('%s (negative): nothing reached the fake engine utility' % case, not EXE_LINE.search(out), out[-800:])
        check('%s (negative): the process ends with exit code 3 (the D118 report route)' % case, rc == 3,
              'rc %s: %s' % (rc, out[-600:]))
        check('%s (negative): the server\'s reason, in server.log: "%s"' % (case, why),
              'multiplayer: ' in st and why in st, st[-1500:])
        check('%s (negative): one report folder whose report.txt says stage server-death, code server-error and quotes the '
              'server\'s reason (server-fatal.txt)' % case,
              len(reps) == 1 and '\nstage: server-death\ncode: server-error\n' in rep and
              "the server's reason (server-fatal.txt): exit 1, code server-error: multiplayer: " in rep and why in rep,
              'reports %d: %s' % (len(reps), rep[:1500]))
        summ = text(reps[0] / 'popup-summary.txt') if len(reps) == 1 else ''
        check('%s (negative): the popup summary is the server\'s generic sentence, with no internal ids' % case,
              'ended the game' in summ and not re.search(r'\b(ticket|D\d{2,3}|5438)\b|#\d+', summ), summ)
        check('%s (negative): SetDLLIFace(NULL) never returned to the stand-in' % case,
              'SetDLLIFace(NULL) ->' not in out, out[-400:])
    m = re.search(r'server pid (\d+)', lt)
    check('%s: the server is gone after the end' % case, m is not None and gone(int(m.group(1)), 15),
          m.group(0) if m else 'no server pid in the log')


def test_standin(s, build_dir, lua_dir, only):
    proxy = build_dir / 'proxy' / 'bin' / 'CvGameCore_Expansion2.dll'
    if not check('standin: built proxy present', proxy.exists(), str(proxy)):
        return
    exe = s / 'standin' / 'sync_send_standin.exe'
    exe.parent.mkdir(parents=True, exist_ok=True)
    if not check('standin: built (the proxy\'s toolchain and STL setting)',
                 rt.build(exe, [HERE / 'sync_send_standin.cpp'], STL)):
        return
    pack = make_pack(s, build_dir)
    if not pack:
        return
    cases = [('on-all', 'all', True, None), ('off-all', 'all', False, None)] + \
        [(c, t, True, w) for c, t, w in NEGATIVE]
    for case, trigger, on, why in cases:
        if only in (None, case):
            run_case(s, build_dir, exe, lua_dir, case, trigger, on, pack, why)


def main():
    global VERBOSE
    ap = argparse.ArgumentParser(description=__doc__.split('\n')[0])
    ap.add_argument('--scratch', type=Path, required=True, help='a directory for the builds, layouts and outputs')
    ap.add_argument('--src', type=Path, required=True, help='the DLL source the build used (FireWorks headers)')
    ap.add_argument('--build', type=Path, default=None, help='server/build_server.py --out directory')
    ap.add_argument('--lua-dir', default=rt.DEFAULT_LUA_DIR, help='a folder with lua51_Win32.dll (the proxy imports it)')
    ap.add_argument('--no-asan', action='store_true')
    ap.add_argument('--only', default=None, help='one stand-in case (on-all, off-all, on-empty, ...)')
    ap.add_argument('-v', action='store_true')
    a = ap.parse_args()
    VERBOSE = rt.VERBOSE = a.v
    s = a.scratch.resolve()
    s.mkdir(parents=True, exist_ok=True)
    build_dir = a.build.resolve() if a.build else None
    t0 = time.perf_counter()
    try:
        test_static(a.src, build_dir)
        if a.only is None:
            test_core(s)
            if a.no_asan:
                skipped('asan (--no-asan)')
            else:
                test_asan(s)
        if build_dir is None:
            skipped('standin (no --build)')
        else:
            test_standin(s, build_dir, a.lua_dir, a.only)
    finally:
        for dk in DESKS.values():
            dk.close()
    bad = [n for n, ok in RESULTS if not ok]
    print('test_sync_send: %d/%d checks passed, %d part(s) skipped (%.0f s)' % (
        len(RESULTS) - len(bad), len(RESULTS), len(SKIPPED), time.perf_counter() - t0))
    return 1 if (bad or SKIPPED) else 0


if __name__ == '__main__':
    sys.exit(main())
