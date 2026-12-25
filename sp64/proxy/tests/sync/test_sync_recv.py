"""Offline test of the receive half of the multiplayer sync checks, form A (ticket 5439, epic 5393 T7b; design note
research/07-architecture-decisions/design-2026-12-08-mp-real-sync-checks.md 3.1, 3.3, 9 item 3): the proxy's archive
look-alike per kind for the EXE's GetSyncArchive (proxy/src/proxy_sync_archive.{h,cpp}) and the server's side
(server/src/remote/srv_remote_sync.cpp, ServerHook_*_GetSyncArchive), behind server.cfg mp_sync_send (default 0: R2's
stop of ticket 5367, unchanged). No game is started; nothing of the EXE is read (D83): what the EXE does is
research/03-dll-engine-boundary/sync-archives-multiplayer.md 3.1 and 3.2. Every run is on a hidden desktop (COMMON rule
14); every report goes under --scratch (VPPROXY_TEST_CONFIG_INI), never into the real Documents folder.

    python -I proxy/tests/sync/test_sync_recv.py --scratch <dir> --src <the DLL source the build used>
        [--build <server/build_server.py --out>] [--lua-dir DIR] [--no-asan] [--only CASE] [-v]

1. static   the look-alikes' virtual orders (proxy_sync_archive.h Element and Archive) against FAutoVariableBase.h and
            FAutoArchive.h in --src, name by name; the wire's constants equal in the proxy and the server; with --build:
            the generated server dispatch of the four GetSyncArchive calls the hand-written ServerHook_*_GetSyncArchive
            (no loud default left for them) and the generated proxy keeps the four ProxyHook_ (5367's) hand-written.
2. core     sync_recv_unit.cpp + proxy_sync_archive.cpp (VP_SYNC_ARCHIVE_OFFLINE) + ipc marshal.cpp with the proxy's
            toolchain (clang-cl -m32, VC9 headers): run, and run with --expect-fail (exit 1, one FAIL line).
3. asan     the same under MSVC /fsanitize=address (x86), with a canary that must be caught (COMMON rule 9).
4. standin  (needs --build) sync_recv_standin.cpp loads the BUILT proxy as the EXE does, boots the real server and hands
            it two fake engine utilities; in the second SetDLLIFace the server's test trigger (VP_SERVER_TEST_SYNC_RECV=1)
            registers one stand-in object per kind (a stand-in archive of six variables: int, vector, bool, int, vector,
            bool) and sends their handles and recorded payloads through netMessageDebugLog; then the EXE's steps:
            words    mp_sync_send=1: per kind the returned archive's words read back (the vtable in the proxy's image,
                     +8 the list, last - first = N, end - first = N + 4096, the padding all the sentinel, the elements
                     distinct and in the image, an empty VC9 set), the names from name() (+0x20), the same archive for a
                     second call; exit 0. This is also the proof that the generated dispatch hands the server's hook the
                     operation word and the payload (the server's info line names the op).
            equal    each kind's recorded payload compared: no mismatch, the stream read to its end, one read of the rest
                     (GetSizeLeft once, SetPosition back once); exit 0.
            differ   the city's payload with variable 0 changed: one mismatch (index 0, its name, the server's text), the
                     server's own line and the stand-in variable's line in VP's format ([DESYNC_DETECTED - FIRST]) in
                     server.log, the apply, the same message again equal; exit 0.
            predict  the EXE calls another element than the payload's: one LOUD line, the cache dropped, the rest answered;
                     exit 0.
            slots    the eleven unused slots: safe values, one LOUD line each; exit 0.
            off      no mp_sync_send (default 0): R2's stop exactly as 5367 (exit 3, one mixed-lobby line, report stage
                     multiplayer code mixed-lobby).
            past, later (negative): an index past N in the first entry (the sentinel) and in the second (the server's
                     different-list answer): R2's stop, exit 3, the reason names the index.
            short, thread (negative): a payload cut short; an element call from another thread: the server ends the
                     game through SrvRemote::ReportAndExit (stage server-death, the server's reason), exit 3.
Exit code 0 when every check passes (a skipped part counts as a failure: --no-asan or no --build gives exit 1).
Outputs only under --scratch. Python 3 standard library only. Hand-written 2026-12-10 (GPL-3.0-or-later), after
proxy/tests/sync/test_sync_send.py (5438) and proxy/tests/sync_archive/test_sync_archive.py (5367).
"""
import argparse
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
sys.path.insert(0, str(REPO / 'proxy' / 'tests' / 'sync_archive'))
sys.path.insert(0, str(HERE))
import test_proxy_rt as rt  # noqa: E402  (toolchain build, layouts, hidden desktops, OnDesktop, report folders)
import test_proxy_pack as tp  # noqa: E402  (pack.py: the DLL pack of a pack=1 layout)
import test_sync_archive as sa  # noqa: E402  (public_rva, kind lookups, gone)
import test_sync_send as ss  # noqa: E402  (virtuals)

SRC = REPO / 'proxy' / 'src'
IPC = REPO / 'ipc'
SERVER_SYNC = REPO / 'server' / 'src' / 'remote' / 'srv_remote_sync.h'
STL = ['/D_SECURE_SCL=0', '/D_HAS_ITERATOR_DEBUGGING=0']
UNIT_SRCS = [HERE / 'sync_recv_unit.cpp', SRC / 'proxy_sync_archive.cpp', IPC / 'src' / 'marshal.cpp']
RESULTS = []
SKIPPED = []
VERBOSE = False
DESKS = {}
# (kind, wrapper class (the newest interface of the chain), the model key of the EXE's slot, the class in the names)
KINDS = [
    ('city', 'ICvCity1', 'ICvCity1::GetSyncArchive()', 'CvCity'),
    ('player', 'ICvPlayer3', 'ICvPlayer1::GetSyncArchive()', 'CvPlayer'),
    ('plot', 'ICvPlot1', 'ICvPlot1::GetSyncArchive()', 'CvPlot'),
    ('unit', 'ICvUnit2', 'ICvUnit1::GetSyncArchive()', 'CvUnit'),
]
TYPES = 'ivbivb'   # the server's stand-in archive (srv_remote_sync.cpp TestArchive)
N = len(TYPES)
PADDING = 4096
INTERNAL_IDS = re.compile(r'\b(ticket|tickets|issue|D\d{2,3}|K\d{2}|5366|5367|5438|5439|R2)\b|#\d+')


def check(name, ok, detail=''):
    RESULTS.append((name, bool(ok)))
    print(('ok   ' if ok else 'FAIL ') + name + (('  [' + str(detail) + ']') if (detail and (VERBOSE or not ok)) else ''))
    return ok


def skipped(name):
    SKIPPED.append(name)
    print('SKIP ' + name + ' (a skipped part counts as a failure)')


def text(p):
    return rt.text(p) if p else ''


def names(cls):
    return ['%s::m_test%d_%s' % (cls, i, t) for i, t in enumerate(TYPES)]


# ---------------------------------------------------------------------------------------------------- 1. static
def const(path, name):
    m = re.search(r'\b%s\s*=\s*(0x[0-9A-Fa-f]+|\d+)u?\b' % re.escape(name), text(path))
    return int(m.group(1), 0) if m else None


def test_static(src, build_dir):
    fw = Path(src) / 'FirePlace' / 'include' / 'FireWorks'
    var = ss.virtuals(fw / 'FAutoVariableBase.h', 'FAutoVariableBase')
    arc = ss.virtuals(fw / 'FAutoArchive.h', 'FAutoArchive')
    el = ss.virtuals(SRC / 'proxy_sync_archive.h', 'Element')
    ar = ss.virtuals(SRC / 'proxy_sync_archive.h', 'Archive')
    if check('static: FAutoVariableBase.h and FAutoArchive.h read from --src', var and arc, str(fw)):
        check('static: Element\'s virtual order is FAutoVariableBase\'s (%d slots)' % len(var), el == var,
              'ours %s; header %s' % (el, var))
        print('    element slots: ' + ', '.join('+0x%02X %s' % (4 * i, v) for i, v in enumerate(var)))
        check('static: compare +0x18, loadDelta +0x08, name +0x20, debugDump +0x28 (the slots the EXE calls)',
              var.index('compare') == 6 and var.index('loadDelta') == 2 and var.index('name') == 8 and
              var.index('debugDump') == 10, var)
        check('static: Archive\'s virtual order is FAutoArchive\'s (%d slots)' % len(arc), ar == arc,
              'ours %s; header %s' % (ar, arc))
    hp = SRC / 'proxy_sync_archive.h'
    pairs = [('kMagic', 'kRecvMagic'), ('kOpInfo', 'kOpInfo'), ('kOpCompare', 'kOpCompare'), ('kOpApply', 'kOpApply'),
             ('kOpStop', 'kOpStop'), ('kOk', 'kRecvOk'), ('kOff', 'kRecvOff'), ('kDifferentList', 'kRecvDifferentList'),
             ('kMaxVars', 'kRecvMaxVars'), ('kMaxBytes', 'kMaxBytes')]
    for a, b in pairs:
        va, vb = const(hp, a), const(SERVER_SYNC, b)
        check('static: %s (proxy) = %s (server) = %s' % (a, b, va), va is not None and va == vb, '%s / %s' % (va, vb))
    check('static: P = 4096 (the R1 note\'s value)', const(hp, 'kPadding') == PADDING, const(hp, 'kPadding'))
    if build_dir is None:
        skipped('static: the build\'s generated code (no --build)')
        return
    sdef = text(build_dir / 'gen' / 'server' / 'server_hook_defaults.gen.cpp')
    sdis = '\n'.join(text(p) for p in sorted((build_dir / 'gen' / 'server').glob('server_dispatch_*.gen.cpp')))
    pdef = text(build_dir / 'gen' / 'proxy' / 'proxy_hook_defaults.gen.cpp')
    for kind, iface, key, _ in KINDS:
        hook = 'ServerHook_%s_GetSyncArchive' % iface
        check('static %s: the generated server dispatch calls %s; no loud default for it is generated' % (kind, hook),
              ('return %s(self, args, ret, ch);' % hook) in sdis and ('bool %s(' % hook) not in sdef,
              'server_dispatch_*.gen.cpp / server_hook_defaults.gen.cpp')
        check('static %s: the proxy\'s ProxyHook_%s_GetSyncArchive stays hand-written (no loud default)' % (kind, iface),
              not rt.is_loud_default(build_dir, key) and ('ProxyHook_%s_GetSyncArchive(' % iface) not in pdef,
              'proxy_hook_defaults.gen.cpp')


# ---------------------------------------------------------------------------------------------------- 2./3. core
def run_unit(argv, label, cwd, env=None, expect_fail=False):
    cp = subprocess.run([str(a) for a in argv] + (['--expect-fail'] if expect_fail else []) + (['-v'] if VERBOSE else []),
                        capture_output=True, text=True, errors='replace', cwd=str(cwd), env=env, timeout=600)
    out = cp.stdout + cp.stderr
    m = re.search(r'sync_recv_unit: (\d+)/(\d+) checks passed', out)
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
    exe = d / 'sync_recv_unit.exe'
    if not check('core: built with the proxy\'s toolchain (clang-cl -m32, VC9 headers)',
                 rt.build(exe, UNIT_SRCS, STL + ['/DVP_SYNC_ARCHIVE_OFFLINE', '/I' + str(IPC / 'include')])):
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
    flags = ['/nologo', '/EHsc', '/W3', '/Zi', '/Oy-', '/fsanitize=address', '/D_CRT_SECURE_NO_WARNINGS',
             '/DVP_SYNC_ARCHIVE_OFFLINE', '/I' + str(SRC), '/I' + str(IPC / 'include')]
    for exe, srcs, fl in (('canary.exe', [d / 'canary.cpp'], ['/nologo', '/Zi', '/Od', '/fsanitize=address']),
                          ('sync_recv_unit.exe', UNIT_SRCS, flags)):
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
    run_unit(memcap + [d / 'sync_recv_unit.exe'], 'core, asan', d, env=env)


# ---------------------------------------------------------------------------------------------------- 4. standin
def desk():
    return DESKS.setdefault('d', rt.desktops.HiddenDesktop('C5T5439'))


def make_pack(s, build_dir):
    """A DLL pack of <build>/bin with a stand-in 32-bit DLL, as test_sync_send.py makes it (pack=1: the shipped layout,
    whose failure route writes the report when the server ends)."""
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


def net_log_slot():
    for ln in text(REPO / 'proxy' / 'model' / 'policy-table.tsv').splitlines():
        c = ln.split('\t')
        if len(c) > 5 and c[0] == 'dll_to_engine' and c[1] == 'ICvEngineUtility1' and c[2] == 'netMessageDebugLog':
            return int(c[4])
    return None


def exe_line(out, kind, what):
    m = re.search(r'^exe: %s %s(.*)$' % (re.escape(kind), re.escape(what)), out, re.M)
    return m.group(1) if m else None


def fields(line):
    return dict(re.findall(r'([\w-]+)=([^ ]*)', line or ''))


def run_case(s, build_dir, exe, lua_dir, pack, case, args):
    on = case != 'off'
    proxy = build_dir / 'proxy' / 'bin' / 'CvGameCore_Expansion2.dll'
    ini = 'mode=on\npack=1\n'
    if on:
        extra = s / ('cfg-extra-%s.txt' % case)
        extra.write_text('mp_sync_send=1\n', encoding='ascii')
        ini += 'server_cfg_extra=%s\n' % extra
    d = rt.layout(s, 'case-' + case, proxy, build_dir, ini=ini, vp64=False)
    shutil.copytree(pack[0], d / 'VP64')
    shutil.copy2(pack[1], d / 'CvGameCore_Expansion2_x86.dll')
    cfg = rt.test_config(s, 'sr-' + case)
    env = {k: v for k, v in os.environ.items() if k not in ('VPPROXY_INI', 'VP_SERVER_TEST_SYNC_SEND',
                                                            'VP_SERVER_TEST_SYNC_RECV')}
    env['VP64_OPTIONS'] = str(s / 'VP64Options.ini')   # never the real Documents\My Games
    env['VPPROXY_TEST_CONFIG_INI'] = str(cfg)           # the reports root under --scratch
    env['VP_SERVER_TEST_SYNC_RECV'] = '1'
    out_file = s / ('standin-%s.txt' % case)
    t0 = time.perf_counter()
    p = rt.OnDesktop(desk().name, [exe, d / 'CvGameCore_Expansion2.dll', lua_dir] + args[:2] + [case] + args[2:],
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
    summ = text(reps[0] / 'popup-summary.txt') if len(reps) == 1 else ''
    print('    %s: exit code %s in %.1f s' % (case, rc, took))
    check('%s: the server ran the test trigger and the stand-in got the four handles' % case,
          'TEST (VP_SERVER_TEST_SYNC_RECV=1)' in st and 'recorded payload' in out, (st[-800:], out[-800:]))
    check('%s: no unexpected slot of the engine utility; no read past the end of the EXE\'s stream' % case,
          "engine utility's slot" not in out and 'the read stream threw' not in out and 'read stream\'s slot' not in out,
          out[-600:])
    if case in ('words', 'equal', 'differ', 'predict', 'slots'):
        check('%s: exit code 0 after an orderly shutdown' % case, rc == 0 and ('standin: done: case %s' % case) in out,
              'rc %s: %s' % (rc, out[-800:]))
        check('%s: no UNIMPLEMENTED or mixed-lobby line; no report' % case,
              'UNIMPLEMENTED' not in lt and 'mixed lobby' not in lt and not reps, lt[-1200:])
        check('%s: the switch reached the server (its info line for each kind asked)' % case,
              'multiplayer: sync check receive served (server.cfg mp_sync_send=1' in st, st[-1200:])
    if case == 'words':
        img = re.search(r'standin: proxy image ([0-9A-F]{8}) size ([0-9A-F]{8})', out)
        for kind, iface, key, cls in KINDS:
            f = fields(exe_line(out, kind, 'list'))
            check('words %s: N = %d, storage N + %d, the padding all the sentinel, elements distinct' % (kind, N, PADDING),
                  f.get('n') == str(N) and f.get('cap') == str(N + PADDING) and f.get('padding-all-sentinel') == '1' and
                  f.get('distinct') == '1', f)
            check('words %s: the archive\'s, the elements\' and the sentinel\'s vtables lie in the proxy\'s image (D228)'
                  % kind, f.get('archive-vtable-in-image') == '1' and f.get('elements-in-image') == '1' and
                  f.get('sentinel-in-image') == '1', f)
            check('words %s: an empty VC9 set at +0x14 (head linked to itself, size 0)' % kind, f.get('set-empty') == '1', f)
            w = (exe_line(out, kind, 'words=') or '').strip()
            ws = [int(x, 16) for x in w.split(',')] if w else []
            check('words %s: 8 words; +8 first, +0x0C = first + 4N, +0x10 = first + 4(N + P)' % kind,
                  len(ws) == 8 and ws[3] - ws[2] == 4 * N and ws[4] - ws[2] == 4 * (N + PADDING), w)
            nm = exe_line(out, kind, 'names=')
            check('words %s: name() (+0x20) of each element: the server\'s names in order' % kind,
                  nm is not None and nm.strip().split(',') == names(cls), nm)
            check('words %s: the same archive for a second GetSyncArchive' % kind,
                  exe_line(out, kind, 'second-open-same=') == '1', out[-400:])
            check('words %s: the server\'s hook got the info op on the object\'s own handle (the generated dispatch hands '
                  'the op word and the payload)' % kind,
                  re.search(r'multiplayer: sync archive info for the %s object .*: %d variables' % (kind, N), st)
                  is not None, st[-1500:])
        check('words: the proxy logged each kind\'s list once', all(
            len(re.findall(r'multiplayer: the %s\'s sync archive look-alike: %d variables' % (k, N), lt)) == 1
            for k, _, _, _ in KINDS), lt[-1500:])
    elif case == 'equal':
        for kind, _, _, _ in KINDS:
            f = fields(exe_line(out, kind, 'recorded compare'))
            check('equal %s: no mismatch; the stream read to its end' % kind,
                  f.get('mismatches') == '0' and f.get('pos') == f.get('size') and f.get('size') not in (None, '0'), f)
            # skips: one per entry, plus the one inside SetPosition (the stand-in's SetPosition is the EXE's: Rewind,
            # then Skip)
            check('equal %s: one read of the rest (GetSizeLeft once, SetPosition back once), a skip per entry' % kind,
                  f.get('sizeleft-calls') == '1' and f.get('setpos') == '1' and f.get('skips') == str(N + 1) and
                  f.get('reads') == str(N + 2), f)
    elif case == 'differ':
        f = fields(exe_line(out, 'city', 'differ compare'))
        check('differ: one mismatch; the stream read to its end', f.get('mismatches') == '1' and f.get('pos') == f.get('size'),
              f)
        m = exe_line(out, 'city', 'differ mismatch')
        check('differ: the mismatch is variable 0, its name from name(), the server\'s debugDump text',
              m is not None and 'index=0 ' in m and ('name=%s' % names('CvCity')[0]) in m and 'TEST stand-in' in m, m)
        a = fields(exe_line(out, 'city', 'differ apply'))
        check('differ: the apply read the stream to its end', a.get('pos') == a.get('size') and a.get('pos'), a)
        g = fields(exe_line(out, 'city', 'again compare'))
        check('differ: the same message again: equal (the apply wrote the sender\'s value)', g.get('mismatches') == '0', g)
        b = fields(exe_line(out, 'city', 'back compare'))
        check('differ: the recorded payload now differs in variable 0, then is applied back', b.get('mismatches') == '1', b)
        check('differ: server.log has the stand-in variable\'s line in VP\'s format',
              re.search(r'\[DESYNC_DETECTED - FIRST\] Variable=%s ' % re.escape(names('CvCity')[0]), st) is not None,
              st[-1500:])
        check('differ: server.log has the server\'s own line for the differing variable',
              re.search(r'multiplayer: sync check: the city object .* differs in %s' % re.escape(names('CvCity')[0]), st)
              is not None, st[-1500:])
        check('differ: one apply line in server.log', len(re.findall(r'multiplayer: sync check apply', st)) >= 1, st[-800:])
    elif case == 'predict':
        f = fields(exe_line(out, 'city', 'predict'))
        check('predict: element 0 equal, element 4 on value 1 not equal, the rest equal, the stream read to its end',
              f.get('eq0') == '1' and f.get('eq-element4-on-value1') == '0' and f.get('rest-equal') == str(N - 2) and
              f.get('pos') == f.get('size'), f)
        check('predict: one LOUD line for the broken prediction', len(re.findall(r'LOUD: .*prediction', lt)) == 1,
              lt[-1500:])
    elif case == 'slots':
        lines = re.findall(r'^exe: slots pass \d (.*)$', out, re.M)
        check('slots: two passes, every safe value (toString "", getVariableName NULL, debugDump(var) "", '
              'stackTraceRemark "", the stream untouched)',
              len(lines) == 2 and all(all(v == '1' for v in fields(ln).values()) for ln in lines), lines)
        loud = re.findall(r'LOUD: the sync archive look-alike\'s (\S+)', lt)
        check('slots: eleven slots, one LOUD line each', len(loud) == 11 and len(set(loud)) == 11, loud)
    elif case == 'off':
        check('off: exit code 3, the call never returned', rc == 3 and 'GetSyncArchive returned' not in out,
              'rc %s: %s' % (rc, out[-600:]))
        line = re.compile(r'^.*multiplayer: ICvCity1::GetSyncArchive\(\) called for the city of handle \(type 0x[0-9A-F]+, '
                          r'id \d+\).*$', re.M)
        check('off: exactly one vpproxy.log line, R2\'s (5367\'s) words', len(line.findall(lt)) == 1, lt[-1500:])
        check('off: one report folder: stage multiplayer, code mixed-lobby', len(reps) == 1 and
              '\nstage: multiplayer\ncode: mixed-lobby\n' in rep, rep[:1200])
        check('off: the server said the switch is off (no look-alike made)',
              'sync check receive is off' in st and 'sync archive look-alike' not in lt, (st[-800:], lt[-800:]))
    elif case in ('past', 'later'):
        bad = N + (5 if case == 'past' else 7)
        check('%s (negative): exit code 3, the call never returned' % case, rc == 3 and 'returned to the EXE' not in out,
              'rc %s: %s' % (rc, out[-600:]))
        check('%s (negative): R2\'s stop with the index in the reason' % case,
              re.search(r'multiplayer: ICvCity1::GetSyncArchive\(\) \(.*index %d.*\) called for the city' % bad, lt)
              is not None, lt[-1500:])
        check('%s (negative): one report folder: stage multiplayer, code mixed-lobby, the player\'s words with no ids'
              % case, len(reps) == 1 and '\nstage: multiplayer\ncode: mixed-lobby\n' in rep and
              'not running the 64-bit patch' in summ and not INTERNAL_IDS.search(summ), (rep[:800], summ))
        if case == 'past':
            check('past (negative): no compare round trip (the sentinel answered)',
                  'multiplayer: sync check compare' not in st, st[-800:])
        else:
            check('later (negative): the server answered a different list', 'different list' in st, st[-800:])
    elif case in ('short', 'thread'):
        why = 'cut short' if case == 'short' else 'another thread'
        check('%s (negative): exit code 3' % case, rc == 3 and 'returned to the EXE' not in out and
              'from another thread returned' not in out, 'rc %s: %s' % (rc, out[-600:]))
        check('%s (negative): the server\'s reason in server.log: "%s"' % (case, why), why in st, st[-1500:])
        check('%s (negative): one report: stage server-death, code server-error, the server\'s reason' % case,
              len(reps) == 1 and '\nstage: server-death\ncode: server-error\n' in rep and why in rep, rep[:1500])
        check('%s (negative): the popup summary is the server\'s generic sentence, with no internal ids' % case,
              'ended the game' in summ and not INTERNAL_IDS.search(summ), summ)
    m = re.search(r'server pid (\d+)', lt)
    check('%s: the server is gone after the end' % case, m is not None and sa.gone(int(m.group(1)), 15),
          m.group(0) if m else 'no server pid in the log')


CASES = ['words', 'equal', 'differ', 'predict', 'slots', 'off', 'past', 'later', 'short', 'thread']


def test_standin(s, build_dir, lua_dir, only):
    proxy = build_dir / 'proxy' / 'bin' / 'CvGameCore_Expansion2.dll'
    if not check('standin: built proxy present', proxy.exists(), str(proxy)):
        return
    set_slot = rt.slot_of(build_dir, 'ICvGameContext1::SetDLLIFace(ICvEngineUtility1 *)')
    log_slot = net_log_slot()
    args = [set_slot, log_slot]
    for kind, iface, key, _ in KINDS:
        args += [sa.public_rva(proxy, '??_7Proxy_%s@@6B@' % iface), rt.slot_of(build_dir, key)]
    if not check('standin: the slots (SetDLLIFace, netMessageDebugLog, the four GetSyncArchive) and the wrapper vtables '
                 'found', None not in args, args):
        return
    exe = s / 'standin' / 'sync_recv_standin.exe'
    exe.parent.mkdir(parents=True, exist_ok=True)
    if not check('standin: built (the proxy\'s toolchain and STL setting)',
                 rt.build(exe, [HERE / 'sync_recv_standin.cpp'], STL)):
        return
    pack = make_pack(s, build_dir)
    if not pack:
        return
    for case in CASES:
        if only in (None, case):
            run_case(s, build_dir, exe, lua_dir, pack, case, args)


def main():
    global VERBOSE
    ap = argparse.ArgumentParser(description=__doc__.split('\n')[0])
    ap.add_argument('--scratch', type=Path, required=True, help='a directory for the builds, layouts and outputs')
    ap.add_argument('--src', type=Path, required=True, help='the DLL source the build used (FireWorks headers)')
    ap.add_argument('--build', type=Path, default=None, help='server/build_server.py --out directory')
    ap.add_argument('--lua-dir', default=rt.DEFAULT_LUA_DIR, help='a folder with lua51_Win32.dll (the proxy imports it)')
    ap.add_argument('--no-asan', action='store_true')
    ap.add_argument('--only', default=None, help='one stand-in case (%s)' % ', '.join(CASES))
    ap.add_argument('-v', action='store_true')
    a = ap.parse_args()
    global_v = a.v
    VERBOSE = rt.VERBOSE = ss.VERBOSE = global_v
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
        for dk in ss.DESKS.values():
            dk.close()
        for dk in sa.DESKS.values():
            dk.close()
    bad = [n for n, ok in RESULTS if not ok]
    print('test_sync_recv: %d/%d checks passed, %d part(s) skipped (%.0f s)' % (
        len(RESULTS) - len(bad), len(RESULTS), len(SKIPPED), time.perf_counter() - t0))
    return 1 if (bad or SKIPPED) else 0


if __name__ == '__main__':
    sys.exit(main())
