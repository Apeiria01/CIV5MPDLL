"""Ticket 0941 (fork issue #14, second reporter; research/05-graphics-composition/hooks-overlays-and-ceg.md section 8):
the server's renderer follows the EXE's adapter on the ring handover too.

On a hybrid-graphics laptop the EXE drew on the integrated GPU and the server on the discrete one (the most dedicated
video memory): every texture shared between the two failed to open (0x80070057) and the fog of war ended the game 10 s
after the map's first frame. The server already picks VPShellHeader::clientLuid when it is set and re-creates its device
once per LUID when the composite names another adapter later (srv_render_host.cpp CreateDevice and the render loop), but
only the composite's version-3 path wrote the field; the product's ring handover left it 0. Ticket 0941 makes the
composite publish its adapter on every path (shell_composite.cpp PublishClient, called from CamOnPresent).

No test of the follow existed (v3 or ring). On a machine with one GPU the composite's LUID can differ from the server's
first pick only through another adapter DXGI lists: the software adapter ("Microsoft Basic Render Driver", WARP), which
the server's PickAdapter takes when it is asked for by LUID. The cases:
  server half (render_host_test.exe, render_handover=ring; this test writes clientLuid into the section as a composite):
    - follow_on_ring: the field set after the first device -> the follow line, a device on the asked adapter, READY;
    - asked_before_start: the field set before the start -> the first device on it, no follow line;
    - unknown_luid_no_loop (negative): a LUID no adapter has -> the largest adapter, one follow attempt only, READY, the
      process alive (an adapter the server cannot open must not loop or fail the renderer);
    - render_luid_wins (negative): render_luid set -> no follow whatever the composite names;
  composite half (test_host.exe with shell_composite.dll, handover=ring, no server; C5_SHELL_BUILD):
    - composite_publishes_on_ring: the section's clientLuid and clientPid equal the host's adapter and pid, and the
      composite logs the publish once.
Every process runs on the hidden desktop (rule 14). A missing build fails (no skip).

    set C5_RENDER_TEST_BUILD=<build_render_tests.py --out DIR>\\bin
    set C5_SHELL_BUILD=<shell\\build.cmd output>
    python -m pytest server/tests/render/fow/test_fow_adapters.py -q -p no:cacheprovider
"""
import os
import re
import struct
import sys
import time
from pathlib import Path

import pytest

HERE = Path(__file__).resolve().parent
RENDER = HERE.parent
REPO = HERE.parents[3]
sys.path.insert(0, str(RENDER))
sys.path.insert(0, str(REPO / "shell" / "tests"))

import renderfx as fx  # noqa: E402
import camblock  # noqa: E402
import shellrun  # noqa: E402

# VPShellHeader (shell/common/shell_shared.h, pack 8): adapterLuid at 32 (static_assert), frameCounter at 296
# (static_assert), then frameQpc, heartbeatQpc, qpcFrequency, framesOverwritten (8 bytes each: 304..335), reqSeq,
# reqWidth, reqHeight, ackSeq (336..351), clientPid at 352, pad1 at 356, clientLuid at 360.
CLIENT_PID_OFFSET = 352
CLIENT_LUID_OFFSET = 360
BOGUS_LUID = 0x7FFFFFFF7FFFFFFF
START_S = 120          # bound of one host run (ended earlier through its stop event)
WAIT_S = 90

RX_ADAPTER = re.compile(r"adapter (\d+): '([^']*)' LUID ([0-9A-F]{16}) VRAM (\d+) MB( \(software\))?")
RX_USING = re.compile(r"using adapter '([^']*)' LUID ([0-9A-F]{16}) \((asked for|largest dedicated video memory)\)")
RX_FOLLOW = re.compile(r"the composite's adapter LUID ([0-9A-F]{16}) differs from ours ([0-9A-F]{16}): device re-created")


@pytest.fixture
def rig(tmp_path, hidden_desktop, built, exe, request):
    r = fx.Rig(tmp_path, hidden_desktop, built, exe, request.node.name[:28].replace("[", "_").replace("]", ""))
    yield r
    r.close()


def set_client(rig, luid, pid=None):
    rig.sec.write(CLIENT_PID_OFFSET, struct.pack("<I", os.getpid() if pid is None else pid))
    rig.sec.write(CLIENT_LUID_OFFSET, struct.pack("<Q", luid))


def wait_text(rig, p, pred, what, timeout=WAIT_S):
    """Polls the render.log text until pred(text) is truthy; fails when the timeout passes or the process ended first."""
    t_end = time.time() + timeout
    while True:
        ended = not p.alive()
        t = rig.text()
        v = pred(t)
        if v:
            return v
        if ended or time.time() >= t_end:
            raise AssertionError("%s: not reached in %.0f s (process %s); render.log tail: %s; stdout tail: %s" % (
                what, timeout, "ended" if ended else "alive", t[-2500:], rig.stdout()[-1500:]))
        time.sleep(0.05)


def adapters(text):
    """The render.log's adapter list of the first device: [(index, description, luid, vram_mb, software)]."""
    out, seen = [], set()
    for m in RX_ADAPTER.finditer(text):
        i = int(m.group(1))
        if i in seen:
            break   # a second enumeration (a re-created device) starts again at 0
        seen.add(i)
        out.append((i, m.group(2), int(m.group(3), 16), int(m.group(4)), bool(m.group(5))))
    return out


def usings(text):
    return [(m.group(1), int(m.group(2), 16), m.group(3)) for m in RX_USING.finditer(text)]


def other_adapter(listed, luid):
    """Another adapter than `luid`: the software adapter first (WARP: on every Windows), else any other."""
    others = [a for a in listed if a[2] != luid]
    assert others, "only one adapter listed (%s): the follow cannot be shown on this machine" % (listed,)
    soft = [a for a in others if a[4]]
    return (soft or others)[0]


def state_ready(rig, p, what):
    def ready(_t):
        s = rig.frame.server()
        assert s["state"] != 4, "renderer FAILED (reason %d): %s" % (s["failReason"], rig.text()[-2500:])
        return s if s["state"] == 2 else None
    return wait_text(rig, p, ready, what)


def first_pick(rig, p):
    """The first device's adapter list and the adapter it took (waits for both)."""
    u = wait_text(rig, p, lambda t: usings(t), "the first device's 'using adapter' line")
    listed = adapters(rig.text())
    assert listed, rig.text()[-2000:]
    return listed, u[0]


def stop_ok(rig, p):
    code = rig.stop(p)
    assert code == 0, rig.stdout()[-2000:]


# ---------------------------------------------------------------------------------------------------------------
# server half

def test_follow_on_ring(rig):
    """clientLuid written after the server's first device (the composite connects later): the device is re-created on
    the composite's adapter once, the server is READY on it."""
    set_client(rig, 0, pid=0)
    p = rig.start_until(bound=START_S, render_handover="ring")
    listed, (desc0, luid0, why0) = first_pick(rig, p)
    assert why0 == "largest dedicated video memory", (desc0, luid0, why0)
    state_ready(rig, p, "READY on the first adapter")
    target = other_adapter(listed, luid0)
    set_client(rig, target[2])
    m = wait_text(rig, p, lambda t: RX_FOLLOW.search(t), "the follow line")
    assert int(m.group(1), 16) == target[2] and int(m.group(2), 16) == luid0, m.group(0)
    u = wait_text(rig, p, lambda t: usings(t)[1:] or None, "the second device's 'using adapter' line")
    assert u[0][1] == target[2] and u[0][2] == "asked for" and u[0][0] == target[1], (u, target)
    state_ready(rig, p, "READY on the composite's adapter")
    time.sleep(2.0)   # the follow is once per LUID: nothing more in the next seconds
    t = rig.text()
    assert len(RX_FOLLOW.findall(t)) == 1 and len(usings(t)) == 2, t[-2500:]
    assert "LOUD: renderer FAILED" not in t, t[-2500:]
    stop_ok(rig, p)


def test_asked_before_start(rig):
    """clientLuid already set when the server starts (the composite was first): the first device is on it, no follow."""
    set_client(rig, 0, pid=0)
    p = rig.start_until(bound=START_S, render_handover="ring")
    listed, (_, luid0, _) = first_pick(rig, p)
    stop_ok(rig, p)
    target = other_adapter(listed, luid0)
    rig.log.unlink()
    set_client(rig, target[2])
    p = rig.start_until(bound=START_S, render_handover="ring")
    u = wait_text(rig, p, lambda t: usings(t), "the first device's 'using adapter' line")
    assert u[0][1] == target[2] and u[0][2] == "asked for", (u, target)
    state_ready(rig, p, "READY on the composite's adapter")
    time.sleep(2.0)
    t = rig.text()
    assert not RX_FOLLOW.search(t) and len(usings(t)) == 1, t[-2500:]
    stop_ok(rig, p)


def test_unknown_luid_no_loop(rig):
    """Negative: the composite names a LUID no adapter has. At the start the server falls back to the largest adapter
    (LOUD 'no adapter with the wanted LUID'); the loop tries the follow once for that LUID, falls back again, stays
    READY; no second attempt, the process alive."""
    set_client(rig, BOGUS_LUID)
    p = rig.start_until(bound=START_S, render_handover="ring")
    u = wait_text(rig, p, lambda t: usings(t), "the first device's 'using adapter' line")
    assert u[0][2] == "largest dedicated video memory", u
    assert "LOUD: no adapter with the wanted LUID" in rig.text(), rig.text()[-2000:]
    state_ready(rig, p, "READY on the largest adapter")
    time.sleep(3.0)
    t = rig.text()
    follows = RX_FOLLOW.findall(t)
    assert len(follows) <= 1, follows   # at most the one attempt for this LUID
    assert all(int(f[0], 16) == BOGUS_LUID for f in follows), follows
    assert rig.frame.server()["state"] == 2 and p.alive(), (rig.frame.server(), t[-2000:])
    assert "LOUD: renderer FAILED" not in t, t[-2500:]
    stop_ok(rig, p)


def test_render_luid_wins(rig):
    """Negative: server.cfg render_luid names the adapter: the composite's LUID is not followed."""
    set_client(rig, 0, pid=0)
    p = rig.start_until(bound=START_S, render_handover="ring")
    listed, (_, luid0, _) = first_pick(rig, p)
    stop_ok(rig, p)
    target = other_adapter(listed, luid0)
    rig.log.unlink()
    set_client(rig, target[2])
    p = rig.start_until(bound=START_S, render_handover="ring", render_luid="%016X" % luid0)
    u = wait_text(rig, p, lambda t: usings(t), "the first device's 'using adapter' line")
    assert u[0][1] == luid0 and u[0][2] == "asked for", u
    state_ready(rig, p, "READY on render_luid's adapter")
    time.sleep(3.0)
    t = rig.text()
    assert not RX_FOLLOW.search(t) and len(usings(t)) == 1, t[-2500:]
    stop_ok(rig, p)


# ---------------------------------------------------------------------------------------------------------------
# composite half

# The taps that read the real EXE stay off on the stand-in (test_lockstep.EXE_TAPS_OFF, ticket 0627).
EXE_TAPS_OFF = dict(water_tap="0", cut_tap="0", decal_tap="0", overlay_tap="0", shadow_tap="0", ice_tap="0",
                    model_fow="0", forest_tap="0", bake_tap="0", tap="0")
RX_HOST_DEVICE = re.compile(r"device FL [0-9a-f]+ on '([^']*)' LUID ([0-9A-F]{8})([0-9A-F]{8})")
RX_PUBLISHED = re.compile(r"published the host adapter LUID ([0-9A-F]{16}) in section '([^']*)'")


def test_composite_publishes_on_ring(tmp_path, hidden_desktop):
    """The composite on the ring handover (the product's) writes its adapter and pid into the section the server reads,
    from the target's Presents (before 0941 only the version-3 path did; the field stayed 0)."""
    run = shellrun.Run(tmp_path / "run", hidden_desktop, "adpub")
    sec = camblock.Section(run.section)   # the server's part: the section exists (magic 0: no server needed)
    try:
        sec.write(CLIENT_PID_OFFSET, struct.pack("<I", 0))
        sec.write(CLIENT_LUID_OFFSET, struct.pack("<Q", 0))
        run.set_ini(mode="composite", handover="ring", lockstep="0", **EXE_TAPS_OFF)
        host = run.start_host(seconds=8)
        line = run.wait_log(r"published the host adapter LUID", timeout_s=30)
        dev = run.wait_log(r"device FL [0-9a-f]+ on '", which="host", timeout_s=10)
        m, d = RX_PUBLISHED.search(line), RX_HOST_DEVICE.search(dev)
        assert m and d, (line, dev)
        host_luid = int(d.group(2) + d.group(3), 16)
        assert int(m.group(1), 16) == host_luid and m.group(2) == run.section, (line, dev)
        luid, = struct.unpack("<Q", sec.read(CLIENT_LUID_OFFSET, 8))
        pid, = struct.unpack("<I", sec.read(CLIENT_PID_OFFSET, 4))
        assert luid == host_luid and luid != 0, (hex(luid), dev)
        assert pid == host.pid, (pid, host.pid)
        # the field cleared (a server re-creating its section) is written again at the next Present; one log line per LUID
        sec.write(CLIENT_LUID_OFFSET, struct.pack("<Q", 0))
        t_end = time.time() + 5
        while time.time() < t_end and struct.unpack("<Q", sec.read(CLIENT_LUID_OFFSET, 8))[0] == 0:
            time.sleep(0.05)
        assert struct.unpack("<Q", sec.read(CLIENT_LUID_OFFSET, 8))[0] == host_luid
        code = host.wait(60)
        assert code == 0, (code, shellrun.tail(run.host_log, 10))
        lines = [ln for ln in run.log_lines() if "published the host adapter LUID" in ln]
        assert len(lines) == 1, lines
    finally:
        run.stop()
        sec.close()
