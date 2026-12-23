"""MSVC cl/lib commands moved out of shell/build.cmd.

The three blocks below are verbatim copies of the :build64, :minhook86 and
:build86 command blocks from build.cmd; the runner joins ^ continuations and
expands %VAR% the way cmd.exe does.
"""
import os
import re
import subprocess
import sys

ROOT = os.path.dirname(os.path.abspath(__file__)) + os.sep
OUT = os.environ["C5_SHELL_BUILD"]
GEN = os.path.join(OUT, "gen")
BIN = os.path.join(OUT, "bin")
OBJ64 = os.path.join(OUT, "obj64")
OBJ86 = os.path.join(OUT, "obj86")
MHOBJ = os.path.join(OUT, "minhook86")
RBUILD = os.path.join(OUT, "render")
MH = os.path.join(ROOT, "third_party", "minhook")
os.environ.update(
    ROOT=ROOT, GEN=GEN, BIN=BIN, OBJ64=OBJ64, OBJ86=OBJ86,
    MHOBJ=MHOBJ, RBUILD=RBUILD, MH=MH,
)

BLOCKS = {
"build64": r"""
rem issue 3407: the options loader (options\src, compiled in as the server does); the residency and the bakers are in c5render
cl /nologo /O2 %CRT64% %SAN% %SAN64DEF% /W3 /EHsc /Zi %EXEINC% /DUNICODE /D_UNICODE /DNOMINMAX /I "%GEN%" /I "%ROOT%common" /I "%ROOT%..\render\include" ^
   /I "%ROOT%..\options\include" ^
   "%ROOT%server\shell_server.cpp" "%ROOT%..\options\src\sp64_options.cpp" ^
   /Fo"%OBJ64%\\" /Fd"%OBJ64%\\" /Fe"%BIN%\shell_server.exe" ^
   /link /DEBUG /OPT:REF "%RBUILD%\c5render.lib" d3d11.lib dxgi.lib dxguid.lib d3dcompiler.lib windowscodecs.lib ole32.lib || exit /b 1
rem issue 3304: lockstep_server.exe, the stand-in version-3 server of shell\tests\test_lockstep.py (test program only)
cl /nologo /O2 %CRT64% %SAN% %SAN64DEF% /W3 /EHsc /Zi %EXEINC% /DUNICODE /D_UNICODE /DNOMINMAX /I "%ROOT%common" ^
   "%ROOT%tests\lockstep_server.cpp" /Fo"%OBJ64%\\" /Fd"%OBJ64%\lockstep_server.pdb" /Fe"%BIN%\lockstep_server.exe" ^
   /link /DEBUG d3d11.lib dxgi.lib || exit /b 1
""",
"minhook86": r"""
cl /nologo /c /O2 %CRT% %SAN% /W3 /Zi /I "%MH%\include" "%MH%\src\buffer.c" "%MH%\src\hook.c" "%MH%\src\trampoline.c" ^
   "%MH%\src\hde\hde32.c" /Fo"%MHOBJ%\\" /Fd"%MHOBJ%\minhook.pdb" || exit /b 1
lib /nologo /OUT:"%MHOBJ%\minhook.x86.lib" "%MHOBJ%\buffer.obj" "%MHOBJ%\hook.obj" "%MHOBJ%\trampoline.obj" "%MHOBJ%\hde32.obj" || exit /b 1
""",
"build86": r"""
rem /MT: static CRT, so the DLL brings no runtime dependency into the game process (asan variant: /MD, see the top)
rem issue 3304: the ring source of issue 3302 (shell\frame\ring_source.cpp, used with handover=ring) is linked in
rem ticket 0778: /PDBALTPATH:%%_PDB%% (as REPRO_LINK in tools\x64-dll\build.py) so the shipped DLL's debug directory names
rem only shell_composite.pdb, not the build folder's absolute path; %% doubled because this is a batch file
cl /nologo /O2 %CRT% %SAN% /W3 /EHsc /Zi %EXEINC% /DUNICODE /D_UNICODE /I "%GEN%" /I "%ROOT%common" /I "%ROOT%frame" %MHDEF% /LD ^
   "%ROOT%composite\shell_composite.cpp" "%ROOT%composite\bake_tap.cpp" "%ROOT%composite\water_tap.cpp" "%ROOT%composite\overlay_tap.cpp" "%ROOT%composite\decal_tap.cpp" "%ROOT%composite\shadow_tap.cpp" "%ROOT%composite\ice_tap.cpp" "%ROOT%composite\forest_tap.cpp" "%ROOT%composite\cut_tap.cpp" "%ROOT%composite\fow_models.cpp" "%ROOT%composite\unit_filter.cpp" "%ROOT%composite\farm_guard.cpp" "%ROOT%composite\landmark_box.cpp" "%ROOT%composite\vtable_index.c" "%ROOT%frame\ring_source.cpp" ^
   /Fo"%OBJ86%\\" /Fd"%OBJ86%\\" /Fe"%BIN%\shell_composite.dll" /link /DEBUG /OPT:REF /PDBALTPATH:%%_PDB%% %SAFESEH% %MHLIB% || exit /b 1
cl /nologo /O2 %CRT% %SAN% /W3 /EHsc /Zi %EXEINC% /DUNICODE /D_UNICODE /I "%GEN%" /I "%ROOT%common" "%ROOT%standin\test_host.cpp" ^
   /Fo"%OBJ86%\\" /Fd"%OBJ86%\\" /Fe"%BIN%\test_host.exe" /link /DEBUG /OPT:REF /SUBSYSTEM:WINDOWS user32.lib shell32.lib || exit /b 1
rem ticket 0877: the stand-in graphics hooker (shell\tests\fake_hooker.cpp, its own MinHook copy), named as RTSS's hook module
rem so the composite's scan names it (shell\tests\test_overlay_hooks.py; test program only, never shipped)
if not exist "%OBJ86%\fakehook" mkdir "%OBJ86%\fakehook"
if not exist "%BIN%\fakehook" mkdir "%BIN%\fakehook"
cl /nologo /O2 %CRT% %SAN% /W3 /EHsc /Zi %MHDEF% /LD "%ROOT%tests\fake_hooker.cpp" ^
   /Fo"%OBJ86%\fakehook\\" /Fd"%OBJ86%\fakehook\RTSSHooks.pdb" /Fe"%BIN%\fakehook\RTSSHooks.dll" /link /DEBUG %MHLIB% || exit /b 1
rem issue 4102: decal_tap_host.exe, the test entry of composite\decal_tap.cpp (shell\tests\test_decal_tap.py; test program only)
cl /nologo /O2 %CRT% %SAN% /W3 /EHsc /Zi %EXEINC% /DUNICODE /D_UNICODE /I "%ROOT%common" /I "%ROOT%composite" "%ROOT%tests\decal_tap_host.cpp" ^
   "%ROOT%composite\decal_tap.cpp" /Fo"%OBJ86%\\" /Fd"%OBJ86%\decal_tap_host.pdb" /Fe"%BIN%\decal_tap_host.exe" /link /DEBUG || exit /b 1
rem ticket 0420: forest_tap_host.exe, the test entry of composite\forest_tap.cpp (shell\tests\test_forest_tap.py; test program only)
cl /nologo /O2 %CRT% %SAN% /W3 /EHsc /Zi %EXEINC% /DUNICODE /D_UNICODE /I "%ROOT%common" /I "%ROOT%composite" "%ROOT%tests\forest_tap_host.cpp" ^
   "%ROOT%composite\forest_tap.cpp" /Fo"%OBJ86%\\" /Fd"%OBJ86%\forest_tap_host.pdb" /Fe"%BIN%\forest_tap_host.exe" /link /DEBUG || exit /b 1
rem ticket 4553: cut_tap_host.exe, the test entry of composite\cut_tap.cpp (shell\tests\test_cut_tap.py; test program only)
cl /nologo /O2 %CRT% %SAN% /W3 /EHsc /Zi %EXEINC% /DUNICODE /D_UNICODE /I "%ROOT%common" /I "%ROOT%composite" "%ROOT%tests\cut_tap_host.cpp" ^
   "%ROOT%composite\cut_tap.cpp" /Fo"%OBJ86%\\" /Fd"%OBJ86%\cut_tap_host.pdb" /Fe"%BIN%\cut_tap_host.exe" /link /DEBUG || exit /b 1
rem issue 4752: unit_filter_host.exe, the stand-in of the unit-draw filter (shell\tests\test_unit_filter.py; test program only:
rem it compiles its test shaders with d3dcompiler_47 at run time and loads shell_composite.dll like test_host.exe)
cl /nologo /O2 %CRT% %SAN% /W3 /EHsc /Zi %EXEINC% /DUNICODE /D_UNICODE /I "%ROOT%common" "%ROOT%tests\unit_filter_host.cpp" ^
   /Fo"%OBJ86%\\" /Fd"%OBJ86%\unit_filter_host.pdb" /Fe"%BIN%\unit_filter_host.exe" /link /DEBUG /SUBSYSTEM:WINDOWS user32.lib shell32.lib d3d11.lib dxgi.lib d3dcompiler.lib || exit /b 1
rem issue 0150: lk_late_test.exe, the unit test of composite\lk_late.h (shell\tests\test_lk_late.py; test program only)
cl /nologo /O2 %CRT% %SAN% /W3 /EHsc /Zi %EXEINC% /I "%ROOT%composite" "%ROOT%tests\lk_late_test.cpp" ^
   /Fo"%OBJ86%\\" /Fd"%OBJ86%\lk_late_test.pdb" /Fe"%BIN%\lk_late_test.exe" /link /DEBUG || exit /b 1
rem ticket 0527: farm_guard_test.exe, the unit test of composite\farm_guard.cpp (shell\tests\test_farm_guard.py; test program only)
cl /nologo /O2 %CRT% %SAN% /W3 /EHsc /Zi %EXEINC% /DUNICODE /D_UNICODE /I "%ROOT%common" /I "%ROOT%composite" "%ROOT%tests\farm_guard_test.cpp" ^
   "%ROOT%composite\farm_guard.cpp" /Fo"%OBJ86%\\" /Fd"%OBJ86%\farm_guard_test.pdb" /Fe"%BIN%\farm_guard_test.exe" /link /DEBUG || exit /b 1
rem ticket 0535: farm_guard_peer.dll, the same test file as a second module with its own copy of composite\farm_guard.cpp (the
rem composite beside the proxy's guard in one process; loaded by farm_guard_test.exe; test program only)
if not exist "%OBJ86%\peer" mkdir "%OBJ86%\peer"
cl /nologo /O2 %CRT% %SAN% /W3 /EHsc /Zi %EXEINC% /DUNICODE /D_UNICODE /DFARM_GUARD_PEER_DLL /LD /I "%ROOT%common" /I "%ROOT%composite" "%ROOT%tests\farm_guard_test.cpp" ^
   "%ROOT%composite\farm_guard.cpp" /Fo"%OBJ86%\peer\\" /Fd"%OBJ86%\peer\farm_guard_peer.pdb" /Fe"%BIN%\farm_guard_peer.dll" /link /DEBUG || exit /b 1
rem ticket 0792: landmark_box_test.exe, the unit test of composite\landmark_box.cpp (shell\tests\test_landmark_box.py; test program only)
cl /nologo /O2 %CRT% %SAN% /W3 /EHsc /Zi %EXEINC% /DUNICODE /D_UNICODE /I "%ROOT%common" /I "%ROOT%composite" "%ROOT%tests\landmark_box_test.cpp" ^
   "%ROOT%composite\landmark_box.cpp" /Fo"%OBJ86%\\" /Fd"%OBJ86%\landmark_box_test.pdb" /Fe"%BIN%\landmark_box_test.exe" /link /DEBUG || exit /b 1
""",
}


def expand_vars(s):
    """Expand %VAR% like cmd.exe: undefined/empty variables become empty, %% -> %."""
    out = []
    i = 0
    while i < len(s):
        if s[i] != "%":
            out.append(s[i])
            i += 1
            continue
        j = s.find("%", i + 1)
        if j < 0:
            out.append(s[i:])
            break
        name = s[i + 1:j]
        out.append("%" if not name else os.environ.get(name, ""))
        i = j + 1
    return "".join(out)


def run_block(block):
    lines = []
    pending = ""
    for raw in block.splitlines():
        s = raw.strip()
        if not s or s.startswith("rem "):
            continue
        if s.endswith("^"):
            pending += s[:-1] + " "
        else:
            lines.append(pending + s)
            pending = ""
    for s in lines:
        s = expand_vars(s)
        m = re.fullmatch(r'if not exist "([^"]+)" mkdir "([^"]+)"', s)
        if m:
            if not os.path.exists(m.group(1)):
                os.makedirs(m.group(2), exist_ok=True)
            continue
        s = s.replace(" || exit /b 1", "")
        if subprocess.run(s).returncode:
            sys.exit(1)


if __name__ == "__main__":
    run_block(BLOCKS[sys.argv[1]])
