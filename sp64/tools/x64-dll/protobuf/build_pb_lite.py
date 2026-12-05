"""Build libprotobuf-lite (protobuf 2.5.0) for the 64-bit game core from source: the SP64 ARM64 build's
(SP64_ARCH=arm64), which has no prebuilt library (deps/vp64build-rel.tar.gz carries the x64 one only).

    python tools/x64-dll/protobuf/build_pb_lite.py --tarball protobuf-2.5.0.tar.gz --out <stubs folder>

The tarball is the upstream release asset
https://github.com/protocolbuffers/protobuf/releases/download/v2.5.0/protobuf-2.5.0.tar.gz (SHA-256 checked, never
committed). The lite sources (src/Makefile.am, libprotobuf_lite_la_SOURCES) are compiled with the target flags of
tools/x64-dll/build.py (SP64_ARCH), /MD /O2, and the repository's ThirdPartyLibs/protobuf25/include first, so the
library and the game core see the same headers (their ARM64 lines: stubs/platform_macros.h, stubs/atomicops.h).
Output: <out>/libprotobuf-lite-x64.lib (the name build.py links, whatever the machine) and <out>/protobuf-lite.log.
"""
import argparse
import hashlib
import shutil
import subprocess
import sys
import tarfile
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parent))
import build as x64build  # noqa: E402  tools/x64-dll/build.py: toolchain, SP64_ARCH, vcvars

REPO = HERE.parents[3]   # the repository root (ThirdPartyLibs)
TARBALL_SHA256 = 'c55aa3dc538e6fd5eaf732f4eb6b98bdcb7cedb5b91d3b5bdcf29c98c293f58e'
TOP = 'protobuf-2.5.0'
LITE_SOURCES = [
    'google/protobuf/stubs/common.cc',
    'google/protobuf/stubs/once.cc',
    'google/protobuf/stubs/stringprintf.cc',
    'google/protobuf/stubs/atomicops_internals_x86_msvc.cc',
    'google/protobuf/extension_set.cc',
    'google/protobuf/generated_message_util.cc',
    'google/protobuf/message_lite.cc',
    'google/protobuf/repeated_field.cc',
    'google/protobuf/wire_format_lite.cc',
    'google/protobuf/io/coded_stream.cc',
    'google/protobuf/io/zero_copy_stream.cc',
    'google/protobuf/io/zero_copy_stream_impl_lite.cc',
]
DEFINES = ['WIN32', '_WINDOWS', 'NDEBUG', '_CRT_SECURE_NO_WARNINGS', '_SCL_SECURE_NO_WARNINGS',
           '_SILENCE_STDEXT_HASH_DEPRECATION_WARNINGS', '_SILENCE_ALL_CXX17_DEPRECATION_WARNINGS',
           '_ITERATOR_DEBUG_LEVEL=0', '_HAS_ITERATOR_DEBUGGING=0', '_MSVC_STL_HARDENING=0']


def main():
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument('--tarball', type=Path, required=True)
    ap.add_argument('--out', type=Path, required=True, help='the stubs folder build.py links (--stubs)')
    ap.add_argument('--work', type=Path, help='scratch folder (default <out>/protobuf-lite-build)')
    a = ap.parse_args()
    out = a.out.resolve()
    work = (a.work or out / 'protobuf-lite-build').resolve()
    out.mkdir(parents=True, exist_ok=True)
    log_f = open(out / 'protobuf-lite.log', 'w', encoding='utf-8')

    def log(s, echo=True):
        if echo:
            print(s, flush=True)
        log_f.write(s + '\n')
    log.close = log_f.close   # build.py's die() closes the log

    digest = hashlib.sha256(a.tarball.read_bytes()).hexdigest()
    if digest != TARBALL_SHA256:
        sys.exit(f'build_pb_lite: {a.tarball}: SHA-256 {digest}, expected {TARBALL_SHA256}')
    if work.exists():
        shutil.rmtree(work)
    work.mkdir(parents=True)
    with tarfile.open(a.tarball) as t:
        members = [m for m in t.getmembers() if m.name.startswith(f'{TOP}/src/') and (m.isfile() or m.isdir())
                   and '..' not in Path(m.name).parts]
        t.extractall(work, members=members)
    src = work / TOP / 'src'
    vsproj = work / 'vsprojects'   # config.h of the MSVC build (vsprojects/config.h), written here
    vsproj.mkdir()
    (vsproj / 'config.h').write_text(
        '/* build_pb_lite.py: protobuf 2.5.0 vsprojects/config.h, extension_set.cc keys its registry by stdext::hash_map */\n'
        '#define HASH_NAMESPACE stdext\n#define HASH_MAP_H <hash_map>\n'
        '#define HASH_SET_H <hash_set>\n#define HAVE_HASH_MAP 1\n#define HAVE_HASH_SET 1\n#define HAVE_ZLIB 0\n',
        encoding='ascii')

    env = x64build.load_vcvars_env(log, work / 'vcvars-env.json')
    args = x64build.target_front(sse=False) + ['/c', '/nologo', '/MD', '/O2', '/GS', '/EHsc', '/fp:precise',
                                               '/Zc:wchar_t', '/Z7', '/std:c++14', '/W0']
    args += [f'/D{d}' for d in DEFINES]
    args += [f'/I{REPO / "ThirdPartyLibs" / "protobuf25" / "include"}', f'/I{src}', f'/I{vsproj}']
    args += x64build.target_tail()
    odir = work / 'obj'
    odir.mkdir()
    log(f'build_pb_lite: arch={x64build.ARCH} clang-cl={x64build.CLANG_CL} out={out}')

    def one(rel):
        obj = odir / (rel.replace('/', '_')[:-3] + '.obj')
        cp = subprocess.run([str(x64build.CLANG_CL)] + args + [str(src / rel), f'/Fo{obj}'], env=env,
                            capture_output=True, text=True, errors='replace')
        return rel, obj, cp.returncode, (cp.stdout + cp.stderr).strip()

    objs, failed = [], 0
    with ThreadPoolExecutor(len(LITE_SOURCES)) as ex:
        for rel, obj, rc, text in ex.map(one, LITE_SOURCES):
            log(f'  compile {rel}: rc={rc}')
            if text:
                log(text)
            failed += rc != 0
            objs.append(obj)
    if failed:
        sys.exit(f'build_pb_lite: FAILED: {failed} source(s) did not compile (see {out / "protobuf-lite.log"})')
    lib = out / 'libprotobuf-lite-x64.lib'
    cp = subprocess.run([str(x64build.LLD_LINK), '/lib', '/nologo', f'/machine:{x64build.LINK_MACHINE.lower()}',
                         f'/out:{lib}'] + [str(o) for o in objs], env=env, capture_output=True, text=True,
                        errors='replace')
    if cp.returncode != 0:
        log((cp.stdout + cp.stderr).strip())
        sys.exit('build_pb_lite: FAILED: lld-link /lib')
    log(f'build_pb_lite: OK: {lib} ({lib.stat().st_size} bytes, {len(objs)} objects)')


if __name__ == '__main__':
    main()
