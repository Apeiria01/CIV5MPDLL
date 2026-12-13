# proxy/helper — sp64helper.exe

The 32-bit helper that turns the 64-bit patch on and off, reports its state and shows the failure report
(`sp64helper.cpp`, `proxy_cfgini.cpp`). Built by `proxy/build_proxy.py` step 5b.

```
sp64helper.cpp           the GUI, the popup, the diagnostic report
proxy_cfgini.cpp/.h      [SP64] on/off/status in the game's config.ini (D125)
sp64helper.rc            the EXE's resources: version info, manifest, icon (plan A)
sp64helper.manifest      asInvoker + supportedOS, embedded as RT_MANIFEST id 1
sp64helper.ico           16, 24, 32, 48, 64, 128 and 256 px; the 256 frame is PNG-encoded
sp64helper-icon.png      the .ico source art (648x648), kept so the icon can be regenerated
```

## Why the resources exist (plan A)

360 judged `sp64helper.exe` a virus on install and quarantined it, which broke the on/off switch, the failure popup and the
diagnostic report (`Downloads/360误报与分发方案.md`, section 1). The EXE used to be a "three-nothing" binary: no signature,
no VERSIONINFO, no manifest, no icon. Plan A of that plan gives it the identity the scanners look for, and the parts an
analyst opens first:

| Resource | Id | What it says |
|---|---|---|
| `VERSIONINFO` | 1 | `CompanyName` Super Power, `ProductName` "Super Power 64-bit patch", `FileDescription` "CIV5MPDLL 64-bit patch helper", `OriginalFilename` sp64helper.exe, the helper's own `FileVersion`, and a `Comments` line naming the four imported DLLs and "no network" |
| `RT_MANIFEST` (24) | 1 | `requestedExecutionLevel asInvoker` (no elevation), `supportedOS` Win7 / 8 / 8.1 / 10-11 |
| `GROUP_ICON` (14) | 1 | the SP emblem: Explorer's file icon, the taskbar and the helper GUI window (`LoadIconW(hInstance, 1)` in `ShowMainGui`, with `IDI_APPLICATION` as the fallback for a build without the .rc step) |

Two rules hold the step together:

1. **The .rc includes nothing.** `rc.exe` has no default include folder of its own and the vendored VC9/SDK 6.0A tree
   cannot be included here (`SpecStrings.h` wants `sal.h`), so `sp64helper.rc` spells the version-info constants out
   instead of `#include <winver.h>`. The step therefore depends on one tool (`toolchain.find_rc()`, `SP64_RC` may name
   it) and on nothing else, which is what makes its `.res` byte-identical on every machine.
2. **The version is the helper's own** (plan A.3): bump `FILEVERSION`/`FileVersion` only when `sp64helper.exe` itself
   changes, never because the mod's version moved. An untouched helper then keeps its bytes, its SHA-256 and its cloud
   reputation across mod releases.

The build checks all three in the linked EXE (`check_helper_resources()`, `llvm-readobj --coff-resources`) and records them
in `build-proxy.json` under `helper.resources` / `helper.file_version`; a missing one fails the build.

## It repeats (plan B)

The plan's F4 is why every release needed a new appeal: a rebuild made a new hash and 360's file-level reputation started
over. The helper now builds byte-identically from an unchanged source:

- `clang-cl` gets `/Brepro`, `-gno-codeview-command-line`, `-fdebug-compilation-dir=VPBUILD` and the `/clang:-ffile-prefix-map=`
  pairs of `tools/x64-dll/build.py` (`repro_cl_args`), with `SOURCE_DATE_EPOCH` fixed (`repro_env`);
- `lld-link` gets `REPRO_LINK` (`/Brepro`, `/PDBALTPATH:%_PDB%`, `/PDBSOURCEPATH:`);
- the two objects are compiled through `compile_all`, which writes the object's own `S_OBJNAME` relative to `<out>/obj`.
  That last one was the gap: step 5b compiled them in its own loop with an absolute `/Fo` path, so the build folder's name
  leaked into the CodeView records and two builds of the same source differed.

Check it before a release (about 10 s, two builds in differently named folders):

```
python -I sp64/proxy/tests/test_helper_build.py
```

The test also holds the resource and import rules above, and a failed check fails the build. Measured 2026-12-10:
662,016 bytes with the first icon, then 655,872 bytes with the 648×648 one, SHA-256
`5d214ecaa61078544b337ba319bec9f73d91f1c54da227790c7dbe2867d19300` from both folders (every change to the icon or the
version changes the hash once, as plan A predicts; nothing else does).

## Regenerating the icon

The `.ico` comes from the project's SP emblem — `sp64helper-icon.png` in this folder (648×648 RGB, the globe with the
golden V and the 超级大国 banner; the original file the project keeps is `2e1d6121030b51284af662e93c76fec1_0.png`) —
resampled with Pillow (`Image.LANCZOS`) into the seven frames above. The source is square, so nothing is stretched:

```python
SIZES = (16, 24, 32, 48, 64, 128, 256)
im = Image.open("sp64helper-icon.png").convert("RGBA")
frames = [im.resize((s, s), Image.LANCZOS) for s in SIZES]
frames[-1].save("sp64helper.ico", format="ICO", sizes=[(s, s) for s in SIZES], append_images=frames[:-1])
```

A new icon or a new version changes the EXE's hash on purpose; everything else should not.

## Distribution and the scanners (plan E)

- **Player whitelist (long term):** add the folder `...\MODS\(1) CIV5MPDLL (v 69)\DLL\` to 360's trust list (信任区) —
  a folder rule survives version upgrades, a file rule by hash does not.
- **Deleting it is safe to say out loud:** without `sp64helper.exe` the game itself still runs; only the on/off switch and
  the failure popup are gone.
- **Hashes in the release notes:** `release.ps1` prints the 32-bit DLL, the 64-bit DLL and now the helper's SHA-256 at the
  end of a release run; `build-proxy.json` carries it too.
- **Appeals:** 360's open platform takes several hashes at once. The body of the appeal (see section 10.3 and appendix A of
  the plan): a modding tool for single-player Civilization V that opens/closes the 64-bit patch, shows the failure reason and
  writes the diagnostic report; imports only `kernel32, user32, gdi32, shell32` (checked by the build, no network library);
  writes only inside the game folder, only the game's own `config.ini`; source open in `sp64/proxy/helper/`.

## Not done here

- **Code signing (plan C)** — the only way to stop "unknown publisher" as such. Self-signed certificates do not help
  (Windows and 360 both call them unknown); OV/EV and the free-for-OSS routes need an application and, for the free ones,
  an OSI licence this project does not have.
- **Removing the EXE (plan D)** — folding `on/off/status` into the 32-bit proxy DLL. That is a startup/failure-path change
  with its own regression cost; the helper keeps its resources until then.
