"""Ticket 0877 step 2 (fork issue #14, the grey world with RivaTuner Statistics Server running): shell_composite.dll names
another hooker in the EXE's process. Ticket 0895 (D315, 2026-11-29): the composite keeps its lead beside such a hooker
through the target swap chain's own vtable copy, and the LOUD lines are keyed on a lost lead, not on a module.

- At load and at each adoption: one line "overlay: <where>: overlays in this process (the EXE): ...", and a plain
  "overlay: note: RivaTuner Statistics Server (RTSS) is loaded in the EXE (...)" line when RTSS's module is in (0877 had
  a LOUD line there: a false alarm, RTSS loads its module into an excluded program too).
- Each hook line ends with "first bytes: no jump (no other hooker)" or the jump chain and the foreign module it lands in.
- At adoption the target gets a vtable copy ("vtable route: ...") whose Present, Present1 and ResizeBuffers slots reach
  the composite first (vtable_hook=1, the shipped default).
- Every 2 s: each enabled hook's first bytes must still lead to this DLL's detour. A Present, Present1 or ResizeBuffers
  taken back while the vtable copy holds is a plain line; without the copy (vtable_hook=0) a LOUD line, and command lists
  executed with no Present through the hooks give a LOUD line at the start of such a run and a plain line at its end. The
  copy replaced by another program is a LOUD line (the lost lead).
- Ticket 0895 (7): the trace window no longer stays open when Presents stop reaching the composite.

test_host.exe with the composite on the hidden desktop (rule 14), --game (command lists on deferred contexts executed on
the immediate context every frame, as the EXE does). Needs C5_SHELL_BUILD (shell/build.cmd). No server is started: the
composite's hooks and logs do not need one. Written 2026-11-28 for this repository (GPL-3.0-or-later).
"""
import re
import shutil

import shellrun

HOST = ("--vsync", "0", "--occluded-sleep", "0", "--load", "after", "--game", "--fake-exe")
HOOK_LINE = re.compile(r"hook (\S+) var (\d) target ([0-9A-F]+) \((\S+)\) orig .* switch hook_\w+ [^;]+; (first bytes: .*)$")
SCAN = re.compile(r"overlay: (at load|at adoption|now): overlays in this process \(the EXE\): (.*)$")
GRAVE = "known to take the game's Present back, fork issue #14"
NOTE_HEAD = ("overlay: note: RivaTuner Statistics Server (RTSS) is loaded in the EXE (RTSSHooks.dll); not an error by itself: "
             "the compositor keeps the game's Present and writes an alarm line into shell_composite.log only if RTSS takes it")
VT_TARGET = re.compile(r"vtable route: the target ([0-9A-F]+): vtable ([0-9A-F]+) \((\S+)\) copied to ([0-9A-F]+) \((\d+) slots\); "
                       r"Present -> (.*), Present1 -> (.*), ResizeBuffers -> (.*) now pass through this DLL first")
VT_SUMMARY = "the target's interface pointer has this DLL's copy"
TOTALS = re.compile(r"pacing totals: why=(\w+) presents=(\d+) ")


def host_run(run, seconds=7, extra=(), env=None):
    run.start_host(*HOST, *extra, seconds=seconds, env=env)
    assert run.host.wait(seconds + 30) == 0, shellrun.tail(run.host_log, 10)
    run.host.close()
    run.host = None
    return run.log_lines()


def scans(lines):
    return [(m.group(1), m.group(2)) for m in (SCAN.search(ln) for ln in lines) if m]


def hook_lines(lines):
    return [m for m in (HOOK_LINE.search(ln) for ln in lines) if m]


def grave_free(desc):
    """A scan's text without a grave module: "none of the known ones", or only modules not known to take the Present (on
    the workstation NVIDIA's nvspcap.dll is in every D3D process, 2026-11-28)."""
    return desc == "none of the known ones" or GRAVE not in desc


def loud(lines):
    return [ln for ln in lines if "LOUD: overlay" in ln]


def presents(lines):
    """The composite's count of the target's Presents: the last "pacing totals" line's (at exit or the newest periodic)."""
    tot = [TOTALS.search(ln) for ln in lines if TOTALS.search(ln)]
    assert tot, [ln for ln in lines if "pacing" in ln][-5:]
    return int(tot[-1].group(2))


def test_no_other_hooker_gives_no_loud_line(run):
    """The plain case, and the negative of every check: no grave module, every hook line says no jump, the target gets its
    vtable copy (its Present slot is dxgi's own function, no jump), and seven seconds of a game-like frame (hundreds of
    ExecuteCommandList calls a second, each frame presented) give no LOUD overlay line."""
    run.set_ini(mode="composite", trace_frames="0")
    lines = host_run(run)
    text = "\n".join(lines)
    s = scans(lines)
    assert [w for w, d in s if w in ("at load", "at adoption") and grave_free(d)] == ["at load", "at adoption"], \
        s or shellrun.tail(run.composite_log, 20)
    hooks = hook_lines(lines)
    names = {m.group(1) for m in hooks}
    assert {"IDXGISwapChain::Present", "ID3D11DeviceContext::ExecuteCommandList"} <= names, sorted(names)
    assert all(m.group(5) == "first bytes: no jump (no other hooker)" for m in hooks), [m.group(0) for m in hooks
                                                                                        if "no jump" not in m.group(5)]
    assert not loud(lines), loud(lines)
    assert "adopted swap chain" in text, shellrun.tail(run.composite_log, 10)
    vt = [VT_TARGET.search(ln) for ln in lines if VT_TARGET.search(ln)]
    assert len(vt) == 1, [ln for ln in lines if "vtable route" in ln]
    assert vt[0].group(3).startswith("dxgi.dll+0x") and vt[0].group(6).startswith("dxgi.dll+0x"), vt[0].group(0)
    # dxgi's entry carries the composite's own inline jump (the copy calls the entry, so the inline hook's chain stays)
    assert "(first bytes: a jump to %s+0x" % run.dll.name in vt[0].group(6), vt[0].group(6)
    assert int(vt[0].group(5)) >= 29, vt[0].group(0)
    assert VT_SUMMARY in text, [ln for ln in lines if "vtable route" in ln]
    assert presents(lines) > 100


def test_vtable_hook_off_makes_no_copy(run):
    """Negative of the copy: vtable_hook=0 logs the route as off at adoption and makes no copy; the picture path is the
    inline hooks', as before 0895 (Presents still counted, no LOUD line)."""
    run.set_ini(mode="composite", trace_frames="0", vtable_hook="0")
    lines = host_run(run)
    assert any("vtable route: off (vtable_hook=0)" in ln for ln in lines), [ln for ln in lines if "vtable" in ln]
    assert not [ln for ln in lines if VT_TARGET.search(ln)]
    assert not loud(lines), loud(lines)
    assert presents(lines) > 100


def test_rtss_module_at_load_and_adoption_is_a_note(run):
    """A module named RTSSHooks.dll in the EXE's process (here: the composite itself under that name, so nothing of RTSS is
    used) gives the plain note at load and again at adoption, each naming the module, the process and the way out if the
    world stays grey; no LOUD line (0877's module-keyed LOUD line was a false alarm: ticket 0895 (6)). The plain scan line
    names it as RTSS's and grave. The 2 s rescan says nothing more (the set did not change)."""
    run.set_ini(mode="composite", trace_frames="0")
    rtss = run.dir / "RTSSHooks.dll"
    shutil.copy2(run.dll, rtss)
    run.dll = rtss
    lines = host_run(run)
    s = scans(lines)
    want = "RTSSHooks.dll (RivaTuner Statistics Server (RTSS); " + GRAVE + ")"
    assert [w for w, d in s if d.startswith(want)] == ["at load", "at adoption"], s or shellrun.tail(run.composite_log, 20)
    assert not [w for w, _ in s if w == "now"], s
    notes = [ln for ln in lines if "overlay: note:" in ln]
    assert len(notes) == 2 and all(NOTE_HEAD in ln for ln in notes), notes
    assert all("Application detection level to None for CivilizationV_DX11.exe (fork issue #14)" in ln for ln in notes), notes
    assert notes[0].endswith("(found at load)") and notes[1].endswith("(found at adoption)"), notes
    assert not loud(lines), loud(lines)
    # the composite's own module is never the foreign one: the hook lines still say no jump
    assert all(m.group(5).startswith("first bytes: no jump") for m in hook_lines(lines))


# ---- with the stand-in hooker (shell/tests/fake_hooker.cpp, bin/fakehook/RTSSHooks.dll) ------------------------------
def fake():
    p = shellrun.bin_dir() / "fakehook" / "RTSSHooks.dll"
    assert p.exists(), "%s missing: build shell/build.cmd of this checkout" % p
    return p


FIRST_JUMP = re.compile(r"^first bytes: a jump to RTSSHooks\.dll\+0x[0-9A-F]+ \(foreign module RTSSHooks\.dll: another hooker "
                        r"was here first\)$")
LOST = re.compile(r"LOUD: overlay: hook (\S+) var (\d) \(dxgi\.dll\) no longer jumps to this DLL's detour: its first bytes E9 "
                  r"(?:[0-9A-F]{2} ){3}[0-9A-F]{2} now jump to RTSSHooks\.dll\+0x[0-9A-F]+ \(foreign module RTSSHooks\.dll\); "
                  r"another program took the function back")
TAKEN = re.compile(r"overlay: hook (\S+) var (\d) \(dxgi\.dll\) taken back: its first bytes E9 (?:[0-9A-F]{2} ){3}[0-9A-F]{2} now "
                   r"jump to RTSSHooks\.dll\+0x[0-9A-F]+ \(foreign module RTSSHooks\.dll\); the swap chain's vtable copy still "
                   r"brings the EXE's calls to this DLL first, then to that program \(ticket 0895\)$")
NO_PRESENT = re.compile(r"LOUD: overlay: command lists run with no Present through this DLL's hooks: (\d+) ExecuteCommandList "
                        r"calls in the last [\d.]+ s, (\d+) Presents seen in all; the Present hooks: (.*); the vtable route: "
                        r"(.*); overlays in this process: (.*)\. The EXE presents past the patch .* \(run (\d+)\)$")
AGAIN = re.compile(r"overlay: Presents through this DLL's hooks again after about ([\d.]+) s without one \((\d+) command lists "
                   r"meanwhile; run 1\)$")
VT_LOST = re.compile(r"LOUD: overlay: the game's swap chain ([0-9A-F]+) no longer uses this DLL's vtable copy: its vtable pointer "
                     r"is now ([0-9A-F]+) \((.*)\), Present -> (.*); another program replaced it")
FAKE_STEP = re.compile(r"fake hooker: (retake|restore) at [\d.]+ s: (\d) functions (?:taken|given) back \(its Present detour ran "
                       r"(\d+) times\)")


def by_name(lines):
    return {(m.group(1), m.group(2)): m.group(5) for m in hook_lines(lines)}


def host_lines(run):
    return run.log_lines("host")


def fake_steps(run):
    return {m.group(1): (int(m.group(2)), int(m.group(3))) for m in (FAKE_STEP.search(ln) for ln in host_lines(run)) if m}


def test_a_hooker_there_first_is_named_on_the_hook_lines(run):
    """dxgi's Present and ResizeBuffers already jump into RTSSHooks.dll when the composite loads (as in the reporter's log):
    their hook lines name the chain and the foreign module; d3d11's functions still say no jump; the note comes at load.
    The target's vtable copy records dxgi's Present entry, whose first bytes lead on. The composite's hooks sit on top of
    the other one's and are reached: no lost hook, no run without Present, no LOUD line at all (0895 (6))."""
    run.set_ini(mode="composite", trace_frames="0")
    lines = host_run(run, extra=("--fake-hooker", str(fake())))
    hl = "\n".join(host_lines(run))
    assert re.search(r"fake hooker: .* hooked [23] of Present", hl), hl[-1500:]
    h = by_name(lines)
    for fn in ("IDXGISwapChain::Present", "IDXGISwapChain::ResizeBuffers"):
        assert FIRST_JUMP.match(h.get((fn, "0"), "")), (fn, h.get((fn, "0")))
    assert h[("ID3D11DeviceContext::ExecuteCommandList", "0")] == "first bytes: no jump (no other hooker)", h
    notes = [ln for ln in lines if "overlay: note:" in ln]
    assert any(ln.endswith("(found at load)") for ln in notes), notes
    assert not loud(lines), loud(lines)
    assert not [ln for ln in lines if TAKEN.search(ln)]
    assert any(VT_TARGET.search(ln) for ln in lines), [ln for ln in lines if "vtable" in ln]


def test_a_hooker_that_takes_present_back_keeps_the_world(run):
    """The fork #14 case with the vtable route (the shipped default): after the composite hooked on top, the other hooker
    writes its jump over dxgi's Present, Present1 and ResizeBuffers again (at 3 s). The 2 s check names each taken function
    once in a plain line (the vtable copy still brings the calls here first); no LOUD line, no run without Present; the
    composite counts Presents to the end, and the other hooker's own Present detour keeps running behind it (RTSS's
    display would stay): its count grows between the retake (3 s) and the step at 9 s."""
    run.set_ini(mode="composite", trace_frames="0")
    lines = host_run(run, seconds=13, extra=("--fake-hooker", str(fake()), "--fake-hooker-retake", "3",
                                             "--fake-hooker-restore", "9"))
    steps = fake_steps(run)
    assert steps.get("retake", (0, 0))[0] >= 2 and "restore" in steps, host_lines(run)[-20:]
    taken = sorted((m.group(1), m.group(2)) for m in (TAKEN.search(ln) for ln in lines) if m)
    assert ("IDXGISwapChain::Present", "0") in taken and ("IDXGISwapChain::ResizeBuffers", "0") in taken, \
        [ln for ln in lines if "overlay" in ln] or shellrun.tail(run.composite_log, 20)
    assert len(taken) == len(set(taken)), taken   # once each
    assert not loud(lines), loud(lines)
    assert not [ln for ln in lines if NO_PRESENT.search(ln)]
    # the other hooker's detour ran on after its retake: through the composite's copy, then dxgi's entry, then its jump
    assert steps["restore"][1] > steps["retake"][1] + 100, steps
    # the composite went on counting the target's Presents after the retake (about 10 s of frames at vsync 0)
    assert presents(lines) > steps["retake"][1] + 100, (presents(lines), steps)


def test_without_the_vtable_route_a_takeback_is_loud(run):
    """The same retake with vtable_hook=0 (the inline hooks alone, the composite before 0895): the 2 s check names the
    lost hooks once each in LOUD lines, and the command lists that go on with no Present through the composite give one
    LOUD line naming the lost Present hook, the route's state and the module: fork #14's grey world, as 0877 saw it."""
    run.set_ini(mode="composite", trace_frames="0", vtable_hook="0")
    lines = host_run(run, seconds=10, extra=("--fake-hooker", str(fake()), "--fake-hooker-retake", "3"))
    assert fake_steps(run).get("retake", (0, 0))[0] >= 2, host_lines(run)[-20:]
    lost = [LOST.search(ln) for ln in lines if LOST.search(ln)]
    names = sorted((m.group(1), m.group(2)) for m in lost)
    assert ("IDXGISwapChain::Present", "0") in names and ("IDXGISwapChain::ResizeBuffers", "0") in names, \
        loud(lines) or shellrun.tail(run.composite_log, 20)
    assert len(names) == len(set(names)), names   # once each, not at every check
    assert all("(no vtable copy on the target: vtable_hook=0 or refused)" in ln for ln in loud(lines) if LOST.search(ln))
    runs = [NO_PRESENT.search(ln) for ln in lines if NO_PRESENT.search(ln)]
    assert len(runs) == 1, [ln for ln in lines if "no Present" in ln]
    m = runs[0]
    assert int(m.group(1)) >= 100, m.group(0)
    assert "IDXGISwapChain::Present var 0 lost to RTSSHooks.dll" in m.group(3), m.group(3)
    assert m.group(4) == "no copy on the target", m.group(4)
    assert m.group(5).startswith("RTSSHooks.dll (RivaTuner Statistics Server (RTSS)"), m.group(5)
    assert not [ln for ln in lines if AGAIN.search(ln)]


def test_the_hook_given_back_ends_the_run(run):
    """vtable_hook=0: the same retake at 3 s, then (at 9 s) the other hooker writes the composite's jump back: the check
    says the hook jumps to the detour again, and the run without Present ends with its plain line (one run, its length and
    lists)."""
    run.set_ini(mode="composite", trace_frames="0", vtable_hook="0")
    lines = host_run(run, seconds=13, extra=("--fake-hooker", str(fake()), "--fake-hooker-retake", "3",
                                             "--fake-hooker-restore", "9"))
    assert "restore" in fake_steps(run), host_lines(run)[-20:]
    text = "\n".join(lines)
    assert "overlay: hook IDXGISwapChain::Present var 0 jumps to this DLL's detour again" in text, \
        [ln for ln in lines if "overlay" in ln]
    assert len([ln for ln in lines if NO_PRESENT.search(ln)]) == 1, [ln for ln in lines if "no Present" in ln]
    again = [AGAIN.search(ln) for ln in lines if AGAIN.search(ln)]
    assert len(again) == 1 and float(again[0].group(1)) >= 2.0 and int(again[0].group(2)) >= 100, \
        [ln for ln in lines if "overlay" in ln]


def test_a_takeback_at_the_first_present_keeps_the_world(run):
    """RTSS's own timing (0877 (a2) [L]: its jump back over Present about 1 s after the game's chain first presented): the
    stand-in hooker takes Present, Present1 and ResizeBuffers back from inside the first Present that reaches it after the
    composite hooked on top (FAKEHOOK_RETAKE_AFTER=1, the composite's adoption Present). With the vtable route the target's
    Presents reach the composite to the end, and the trace of trace_frames=2 closes after its two frames."""
    run.set_ini(mode="composite", trace_frames="2")
    lines = host_run(run, seconds=8, extra=("--fake-hooker", str(fake())), env={"FAKEHOOK_RETAKE_AFTER": "1"})
    assert any(TAKEN.search(ln) and "IDXGISwapChain::Present var 0" in ln for ln in lines), \
        [ln for ln in lines if "overlay" in ln] or shellrun.tail(run.composite_log, 20)
    assert not loud(lines), loud(lines)
    assert presents(lines) > 100, [ln for ln in lines if "pacing totals" in ln]
    assert not [ln for ln in lines if "trace lines without a Present" in ln]


def test_the_trace_ends_when_presents_stop(run):
    """Ticket 0895 (7): fork #14's state exactly: vtable_hook=0, the take-back inside the adoption Present, trace_frames=2,
    so the trace window opened by the adoption never saw its second Present. The composite's trace (a line for every
    clear, bind and list of the immediate context: millions over a game in 0877 (a1), with the three EXCEPTION 0xC0000096
    lines) now ends after 4000 lines without a Present, with one line saying so; no trace line follows it."""
    run.set_ini(mode="composite", trace_frames="2", vtable_hook="0")
    lines = host_run(run, seconds=8, extra=("--fake-hooker", str(fake())), env={"FAKEHOOK_RETAKE_AFTER": "1"})
    assert any(LOST.search(ln) and "IDXGISwapChain::Present var 0" in ln for ln in lines), \
        loud(lines) or shellrun.tail(run.composite_log, 20)
    ends = [i for i, ln in enumerate(lines) if "trace: 4000 trace lines without a Present of the target: the trace ends" in ln]
    assert len(ends) == 1, [ln for ln in lines if "trace" in ln][-5:]
    assert not [ln for ln in lines[ends[0] + 1:] if "trace:   " in ln], [ln for ln in lines[ends[0] + 1:] if "trace:   " in ln][:3]
    assert len([ln for ln in lines[:ends[0]] if "trace:   " in ln]) >= 3000
    assert not [ln for ln in lines if "EXCEPTION" in ln], [ln for ln in lines if "EXCEPTION" in ln]


def test_a_hooker_that_replaces_the_vtable_is_loud(run):
    """The lost lead of the vtable route: at 3 s the stand-in hooker takes the inline functions back AND gives the swap
    chain object a vtable of its own whose Present slot calls dxgi's entry directly (FAKEHOOK_VTABLE=1). The 2 s check says
    LOUD that the object no longer uses the composite's copy (once), and the run without Present follows with the route's
    state named: the patch loses the picture, and says so."""
    run.set_ini(mode="composite", trace_frames="0")
    lines = host_run(run, seconds=10, extra=("--fake-hooker", str(fake()), "--fake-hooker-retake", "3"),
                     env={"FAKEHOOK_VTABLE": "1"})
    vl = [VT_LOST.search(ln) for ln in lines if VT_LOST.search(ln)]
    assert len(vl) == 1, loud(lines) or shellrun.tail(run.composite_log, 20)
    assert vl[0].group(4).startswith("RTSSHooks.dll+0x"), vl[0].group(0)
    runs = [NO_PRESENT.search(ln) for ln in lines if NO_PRESENT.search(ln)]
    assert len(runs) == 1 and runs[0].group(4) == "the target's copy replaced by another program", \
        [ln for ln in lines if "no Present" in ln]


def test_a_fault_in_the_omset_handler_keeps_the_composite(run):
    """Ticket 0895 (7): one privileged-instruction fault (0xC0000096, the code 0877 (a1) saw) inside a deferred context's
    OMSetRenderTargets handler (fault_test=omset). Before 0895 one such fault disabled the composite for the process (a grey
    world with Presents arriving). Now the line keeps its head, names the address and module, the context and the first
    view with its vtable's module, and says the composite stays on (only a storm of 5 within 10 s disables it); the context
    is still looked at (a first version stopped looking at it, and live a third of the frames then missed the insertion);
    no stats line says DISABLED, the insertion misses no more frames after the fault than before, and the composite counts
    Presents to the end."""
    run.set_ini(mode="composite", trace_frames="0", fault_test="omset")
    lines = host_run(run, seconds=6)
    exc = [ln for ln in lines if "EXCEPTION 0x" in ln]
    assert len(exc) == 1, exc or shellrun.tail(run.composite_log, 20)
    m = re.search(r"EXCEPTION 0xC0000096 in OMSetRenderTargets hook \(another context ([0-9A-F]+), (\d+) views, dsv [0-9A-F]+\) at "
                  r"[0-9A-F]+ \((.*)\) - the composite stays on \(fault 1 in this process; disabled at 5 within 10 s\); first view "
                  r"([0-9A-F]+), its vtable [0-9A-F]+ \((\S+)\) \(thread \d+, ticket 0895\)$", exc[0])
    assert m, exc[0]
    assert m.group(5).startswith("d3d11.dll+0x"), m.group(5)   # a real view: its vtable is d3d11's
    i = lines.index(exc[0])
    after = lines[i + 1:]
    assert not [ln for ln in after if " stats " in ln and "DISABLED" in ln], [ln for ln in after if "DISABLED" in ln][:3]
    assert not [ln for ln in lines if "composite disabled" in ln]
    assert presents(lines) > 100

    def missed(part):
        rows = [re.search(r" stats .*\bframes=(\d+) .*\bmissed_ins=(\d+)", ln) for ln in part]
        rows = [r for r in rows if r]
        return sum(int(r.group(2)) for r in rows), sum(int(r.group(1)) for r in rows)
    mb, fb = missed(lines[:i])
    ma, fa = missed(after)
    assert fa > 100 and ma / fa <= max(0.02, 2 * mb / max(fb, 1)), (mb, fb, ma, fa)


def test_back_buffer_views_are_listed_not_looked_up(run):
    """Ticket 0895 (7), the cause: every bind of the back buffer on a deferred context made the handler call GetResource
    and Release on the view, i.e. the swap chain's own Release in dxgi, hundreds of times a second; RTSS writing its jump
    over that Release meanwhile gave the 0xC0000096 faults [L, oldpc]. Now the first bind of each back-buffer view lists
    it (one line; no reference is held, so the old chain can go away at a recreation), later binds are answered from the
    list, and the list is emptied at a new swap chain (test_host --recreate-at): the new chain's views are listed anew."""
    run.set_ini(mode="composite", trace_frames="0")
    lines = host_run(run, seconds=8, extra=("--recreate-at", "4"))
    held = [ln for ln in lines if re.search(r"back buffer view [0-9A-F]+ of [0-9A-F]+ listed \(\d now\)", ln)]
    assert held, [ln for ln in lines if "back buffer" in ln][:5] or shellrun.tail(run.composite_log, 20)
    assert len(held) <= 6, held   # a few views per back buffer, not one per bind
    assert any("released all composite resources" in ln for ln in lines), shellrun.tail(run.composite_log, 20)
    # the recreated chain was adopted and its back buffer's views held anew
    adopted = [i for i, ln in enumerate(lines) if "adopted swap chain" in ln]
    assert len(adopted) >= 2, [ln for ln in lines if "adopted" in ln]
    assert any(i > adopted[1] for i, ln in enumerate(lines) if ln in held), held
    assert not [ln for ln in lines if "EXCEPTION" in ln]
    assert presents(lines) > 100
