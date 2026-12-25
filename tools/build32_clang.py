# build32_clang.py - build the 32-bit CvGameCore_Expansion2.dll with clang-cl -m32 against the vendored VC9 /
# 6.0A headers and libraries (third_party/vc9-runtime; no VS 2008 or VS 2013 install), without MSBuild.
#
#   python build32_clang.py --src D:\Git\CIV5\dyy\CIV5MPDLL_32 --out %TEMP%\mpdll32-clang [--jobs 12]
#                           [--no-fireworks-lib] [--linker auto|lld|link] [--extra-lib <path.lib>] [--keep-going]
#
# The flags, defines and the compiler environment are the ones proxy/gen/toolchain.py uses for the proxy (proven
# by the shipped x86 proxy): clang-cl -m32 -fms-compatibility-version=15.00 against the vendored VC9 / 6.0A SDK
# headers and libraries (no VS 2008 install), /MD (msvcr90), /EHsc, /Zc:wchar_t, -msse3.
#
# The closed libraries (FireWorksWin32.lib, CvWorldBuilderMapWin32.lib, ...) carry /GL objects, which lld-link
# refuses: the default --linker auto then links with the VS 2022 link.exe (/LTCG). Their VS 2013 CRT needs
# comsuppw.lib (vendored) and __ftol3 (tools/x86/msvc2013_math_helpers.cpp), so the closed build needs neither
# VS 2008 nor VS 2013: clang-cl, Python, VS 2022 and this repository. The source list and the include directories come from the
# 32-bit project file (CvGameCoreDLL_Expansion2.vs2010.vcxproj), so this build always matches what MSBuild would
# compile.
#
# Phase 1 of the no-closed-libs plan: --no-fireworks-lib drops FirePlace\lib\FireWorksWin32.lib from the link
# and compiles the open replacements in <toolchain>\64bit\tools\x64-dll\closedlib-stubs\FireWorks instead
# (--stubs names that folder).
import argparse
import os
import re
import subprocess
import sys
try:
    sys.stdout.reconfigure(encoding='utf-8', errors='replace')
except Exception:
    pass
import tempfile
import time
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

HERE = Path(__file__).resolve().parent

def _pick_llvm_dir():
    import shutil
    cands = []
    env = os.environ.get('VP64_LLVM_BIN') or os.environ.get('VP_LLVM_BIN')
    if env:
        cands.append(env)
    cands += [r'D:\Tools\LLVM\bin', r'C:\Program Files\LLVM\bin']
    found = shutil.which('clang-cl.exe') or shutil.which('clang-cl')
    if found:
        cands.append(os.path.dirname(found))
    for c in cands:
        if os.path.isfile(os.path.join(c, 'clang-cl.exe')):
            return c
    return r'C:\Program Files\LLVM\bin'


_LLVM_DIR = _pick_llvm_dir()
CLANG = os.path.join(_LLVM_DIR, 'clang-cl.exe')
LLD = os.path.join(_LLVM_DIR, 'lld-link.exe')
def _pick_msvc_link():
    import glob
    env = os.environ.get('VP64_MSVC_LINK')
    if env and os.path.isfile(env):
        return env
    cands = []
    for base in (r'C:\Program Files\Microsoft Visual Studio\2022', r'C:\Program Files (x86)\Microsoft Visual Studio\2022'):
        for ed in ('Community', 'Professional', 'Enterprise', 'BuildTools'):
            cands += glob.glob(os.path.join(base, ed, 'VC', 'Tools', 'MSVC', '*', 'bin', 'HostX64', 'x86', 'link.exe'))
    cands.sort(reverse=True)
    for c in cands:
        if os.path.isfile(c):
            return c
    return r'C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Tools\MSVC\14.29.30133\bin\HostX64\x86\link.exe'


LINK_EXE = _pick_msvc_link()

INCLUDES = ['CvGameCoreDLL_Expansion2', 'CvGameCoreDLL_Expansion2\\Lua', 'CvWorldBuilderMap\\include',
            'CvGameCoreDLLUtil\\include', 'CvLocalization\\include', 'CvGameDatabase\\include', 'FirePlace\\include',
            'FirePlace\\include\\FireWorks', 'ThirdPartyLibs\\Lua51\\include', 'ThirdPartyLibs\\protobuf25\\include']
# VP32_CLANG: the 32-bit clang build links the closed CvGameCoreDLLUtilWin32.lib (which has the
# PlayerVoteTypes stream operators), so CvGameCoreEnumSerialization.cpp must not define them again.
DEFINES = ['VP32_CLANG', '_SILENCE_STDEXT_HASH_DEPRECATION_WARNINGS', '_SECURE_SCL=0', '_HAS_ITERATOR_DEBUGGING=0', 'FXS_IS_DLL', 'FINAL_RELEASE', 'WIN32', 'NDEBUG', '_WINDOWS',
           '_USRDLL', 'CVGAMECOREDLL_EXPORTS', '_CRT_SECURE_NO_WARNINGS', 'EXTERNAL_PAUSING', '_WINDLL',
           'STRONG_ASSUMPTIONS', 'VPRELEASE_ERRORMSG']
# the project's own AdditionalDependencies, in its order
PROJECT_LIBS = ['CvWorldBuilderMapWin32.lib', 'CvGameCoreDLLUtilWin32.lib', 'CvLocalizationWin32.lib',
                'CvGameDatabaseWin32.lib', 'FireWorksWin32.lib', 'FLuaWin32.lib', 'lua51_Win32.lib', 'winmm.lib',
                'libprotobuf-lite.lib']
# where each of those lives (relative to the source tree); libprotobuf-lite is in Debug/ in the project
LIB_DIRS = ['CvWorldBuilderMap\\lib', 'CvGameCoreDLLUtil\\lib', 'CvLocalization\\lib', 'CvGameDatabase\\lib',
            'FirePlace\\lib', 'ThirdPartyLibs\\Lua51\\lib', 'ThirdPartyLibs\\protobuf25\\lib\\Debug']


def compiler_env():
    """VC9 headers/libraries and the 6.0A SDK from the vendored tree (third_party/vc9-runtime): no VS 2008 install."""
    vendored = HERE.parent / 'third_party' / 'vc9-runtime'
    if not (vendored / 'include' / 'vc9').is_dir():
        sys.exit('build32_clang: third_party/vc9-runtime is missing (%s): the 32-bit build takes the VC9 / 6.0A headers '
                 'and libraries from there; no VS 2008 install is used' % vendored)
    env = dict(os.environ)
    env['INCLUDE'] = ';'.join([str(vendored / 'include' / 'vc9'), str(vendored / 'include' / 'sdk6')])
    env['LIB'] = str(vendored / 'lib')
    env['VSCMD_SKIP_SENDTELEMETRY'] = '1'
    return env


def sources_of(src):
    lst = src / 'CvGameCoreDLL_Expansion2' / 'dll-sources.txt'
    rel = [l.strip() for l in lst.read_text(encoding='utf-8').splitlines() if l.strip()]
    return [src / 'CvGameCoreDLL_Expansion2' / r for r in rel]


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--src', required=True)
    ap.add_argument('--out', required=True)
    ap.add_argument('--jobs', type=int, default=12)
    ap.add_argument('--stubs', default=r'C:\Users\123\AppData\Local\Temp\vp64src1\64bit\tools\x64-dll\closedlib-stubs')
    ap.add_argument('--no-fireworks-lib', action='store_true')
    ap.add_argument('--extra-src', action='append', default=[])
    ap.add_argument('--extra-lib', action='append', default=[])
    ap.add_argument('--extra-include', action='append', default=[])
    ap.add_argument('--exclude', action='append', default=[])
    ap.add_argument('--linker', choices=['auto', 'lld', 'link'], default='auto',
                    help='auto: link.exe for the closed libraries (their /GL objects need its /LTCG), lld for the '
                         'open replacement sources')
    ap.add_argument('--drop-lib', action='append', default=[])
    ap.add_argument('--keep-going', action='store_true')
    ap.add_argument('--show-includes', action='store_true', help='write out/headers.txt with every header the sources pull in')
    a = ap.parse_args()
    src = Path(a.src).resolve()
    out = Path(a.out).resolve()
    obj = out / 'obj'
    obj.mkdir(parents=True, exist_ok=True)
    t0 = time.time()

    env = compiler_env()
    print('clang-cl env: the vendored VC9/6.0A tree, LIB entries %d' % len(env.get('LIB', '').split(';')))

    inc = ['/I' + str(src / i) for i in INCLUDES] + ['/I' + x for x in a.extra_include]
    flags = ['-m32', '/c', '/MD', '/EHsc', '/Zc:wchar_t', '-msse3', '-Wno-everything',
             '/clang:-fms-compatibility-version=15.00', '/D_USE_DECLSPECS_FOR_SAL=1',
             '/clang:-fno-threadsafe-statics',
             '/FI' + str(HERE / 'vp32_prelude.h'), '/FI' + 'CvGameCoreDLLPCH.h', '/Fo' + str(obj) + '\\']
    flags += ['/D' + d for d in DEFINES] + inc
    if a.show_includes:
        flags.append('/showIncludes')
    if a.no_fireworks_lib:
        # FireWorksWin32.lib is dropped: the DLL must free FString buffers the way the game EXE
        # allocates them (the EXE's own memory hooks / small-object allocator), see
        # FirePlace/include/FireWorks/FStringA.inl. The closed build keeps plain delete[].
        flags.append('/DVP32_STRING_BLOCK_HOOK')

    srcs = [s for s in sources_of(src) if not any(re.search(x, s.name) for x in a.exclude)]
    if not a.no_fireworks_lib:
        # the closed libraries' objects call __ftol3/__ltod3 from the VS 2013 CRT: the helper file provides them, so
        # the closed build needs no VS 2008/VS 2013 install either (link.exe of VS 2022 is used)
        srcs.append(HERE / 'x86' / 'msvc2013_math_helpers.cpp')
    print('sources: %d' % len(srcs))
    if a.no_fireworks_lib:
        stubs = list((Path(a.stubs) / 'FireWorks').glob('*.cpp')) + list((Path(a.stubs) / 'common').glob('*.cpp'))
        print('open FireWorks stubs: %d file(s)' % len(stubs))
    else:
        stubs = []
    for extra in a.extra_src:
        stubs.append(Path(extra))
    objs = []

    seen = []

    def build(one):
        o = obj / (one.stem + '.obj')
        f = [x for x in flags if not ('closedlib-stubs' in str(one) and x.startswith('/FI'))]
        argv = [CLANG] + f + [str(one)]
        r = subprocess.run(argv, capture_output=True, text=True, errors='replace', env=env)
        if r.returncode == 0 and a.show_includes:
            for line in (r.stdout + r.stderr).splitlines():
                if 'including file:' in line:
                    seen.append(line.split('including file:', 1)[1].strip())
        return one, o, r

    failed = []

    def log_fail(one, r):
        errs = [l for l in (r.stdout + r.stderr).splitlines() if 'error' in l.lower()]
        print('FAILED %s' % one.name)
        for l in errs[:12]:
            print('   ' + l)
        failed.append(one)

    with ThreadPoolExecutor(max_workers=a.jobs) as ex:
        for one, o, r in ex.map(build, srcs + stubs):
            if r.returncode == 0:
                objs.append(o)
            else:
                log_fail(one, r)
                if not a.keep_going:
                    break
    if failed:
        sys.exit('compile failed for %d file(s); %d object(s) made in %.0f s' % (len(failed), len(objs), time.time() - t0))
    if a.show_includes:
        heads = out / 'headers.txt'
        heads.write_text('\n'.join(sorted(set(seen))) + '\n', encoding='utf-8')
        print('headers: %d -> %s' % (len(set(seen)), heads))

    # link
    libs = []
    for lib in PROJECT_LIBS:
        if any(lib.lower() == d.lower() for d in a.drop_lib):
            print('dropped lib: %s' % lib)
            continue
        if a.no_fireworks_lib and lib.lower() == 'fireworkswin32.lib':
            continue
        found = None
        for d in LIB_DIRS:
            p = src / d / lib
            if p.exists():
                found = p
                break
        if found is None:
            print('WARNING: %s not found in the tree; letting the linker search the environment' % lib)
            libs.append(lib)
        else:
            libs.append(str(found))
    for extra in a.extra_lib:
        libs.append(extra)

    dll = out / 'CvGameCore_Expansion2.dll'
    # The closed libraries' objects are /GL: lld-link refuses them ('not a native COFF file'), link.exe links them with
    # /LTCG. Without the closed libraries (--no-fireworks-lib + stubs) lld is enough.
    use_link = a.linker == 'link' or (a.linker == 'auto' and not a.no_fireworks_lib)
    linker = LINK_EXE if use_link else LLD
    argv = [linker, '/DLL', '/OUT:' + str(dll), '/DEF:' + str(src / 'CvGameCoreDLL_Expansion2' / 'CvGameCoreDLL.def'),
            '/DEBUG', '/OPT:REF', '/OPT:ICF', '/NOLOGO', '/LTCG'] + ([] if use_link else ['/ERRORLIMIT:50']) + [str(o) for o in objs] + libs + \
           ['kernel32.lib', 'user32.lib', 'gdi32.lib', 'winspool.lib', 'comdlg32.lib', 'advapi32.lib',
            'shell32.lib', 'ole32.lib', 'oleaut32.lib', 'uuid.lib', 'odbc32.lib', 'odbccp32.lib']
    r = subprocess.run(argv, capture_output=True, text=True, errors='replace', env=env)
    if r.returncode != 0:
        print((r.stdout + r.stderr)[-6000:])
        sys.exit('link failed')
    print('OK in %.0f s: %s (%d bytes)' % (time.time() - t0, dll, dll.stat().st_size))


if __name__ == '__main__':
    main()
