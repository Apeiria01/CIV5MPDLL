"""Ticket 0899: a redraw of the camera already published (the scene got dirty after its draw, here a visible tile's idle
re-bake) is left out while the publish block says lockstep = 1 and a new camera was drawn less than 50 ms ago: the
composite took that frame and never takes it again, and the next camera draws the dirty scene. With a still EXE (no new
camera for 50 ms: the rigs' single camera) the redraw is drawn as before, so the new picture is still published.
C5_RENDER_REDRAW_DRAWN=1 (TEST ONLY) draws every redraw (the behaviour before 0899). research/05-graphics-composition/
terrain-bake-residency.md 10.5.

The rig of test_residency_source.py's feed cases (render_host_test.exe, fake composite on a hidden desktop, the stand-in
baker): the feed's second round changes 12 plots of the 6 x 2 map, the tiles around them are raised and re-baked in
idle() (stale tiles are not re-baked before the draw by default), and the camera sees them, so each re-bake makes the scene
dirty. Every negative case checks the outputs and the exit code.
"""
import re
import threading
import time

import pytest

import renderfx as fx

ENV = "C5_RENDER_REDRAW_DRAWN"


@pytest.fixture
def rig(tmp_path, hidden_desktop, built, exe, request):
    r = fx.Rig(tmp_path, hidden_desktop, built, exe, request.node.name[:28].replace("[", "_").replace("]", ""))
    yield r
    r.close()


def redraw_lines(text):
    """The 'redraws 1s:' lines as dicts (this second's skipped / drawn, the run's tot_skipped / tot_drawn, the first wakes)."""
    out = []
    for ln in text.splitlines():
        if "redraws 1s:" not in ln:
            continue
        body = ln.split("redraws 1s:")[1]
        head, _, rest = body.partition("| tot")
        tot, _, wake = rest.partition("| first_wake")
        d = {k: float(v) for k, v in re.findall(r"(\w+)=(-?[\d.]+)", head)}
        d.update({"tot_" + k: float(v) for k, v in re.findall(r"(\w+)=(-?[\d.]+)", tot)})
        d.update({k: float(v) for k, v in re.findall(r"(\w+)=(-?[\d.]+)", wake)})
        out.append(d)
    return out


class Cameras:
    """The composite under lockstep with a still camera: every 1/hz s the same view as a new frame (camera block F with
    presentCount F - 1, the publish block's F with lockstep = 1, <base>.Cam), as the EXE publishes one every frame."""

    def __init__(self, rig, cam, hz=60.0, first=2):
        self.rig, self.cam, self.hz, self.f = rig, cam, hz, first
        self.stop = threading.Event()
        self.th = threading.Thread(target=self.run, daemon=True)

    def run(self):
        while not self.stop.is_set():
            self.rig.sec.write_camera(fx.synth_camera(frame=self.f, present=self.f - 1))
            self.rig.frame.publish(self.f)
            self.cam.set()
            self.f += 1
            time.sleep(1.0 / self.hz)

    def __enter__(self):
        self.th.start()
        return self

    def __exit__(self, *a):
        self.stop.set()
        self.th.join(5)


def start(rig, monkeypatch, redraw_env, fit=None):
    """Camera 1 published (lockstep) and drawn, the field, then the feed's two rounds 1.5 s apart (the second raises the
    visible tiles around 12 plots). Returns (the process, <base>.Cam)."""
    if redraw_env is None:
        monkeypatch.delenv(ENV, raising=False)
    else:
        monkeypatch.setenv(ENV, redraw_env)
    if fit is not None:
        monkeypatch.setenv("C5_RENDER_BAKE_FIT", fit)
    cam = fx.Event(rig.section + ".Cam")
    rig.events.append(cam)
    rig.sec.write_camera(fx.synth_camera(frame=1, present=0))
    rig.frame.publish(1)
    cam.set()
    rig.tap(load_seq=1)
    p = rig.start_until(feed_plots=20, feed_delay_ms=1500, render_tiles="bake", render_baker="standin",
                        render_test_bake_cpu_ms=2, extra=["--feed-rounds", "2", "--feed-field", "improvement"])
    rig.wait_log(r"pacing: the composite publishes: woken by <base>.Cam", p=p)
    return p, cam


def rebaked(d):
    return d["feed_plots"] >= 40 and d["rebakes"] > 0 and d["pending"] == 0


def test_still_exe_redraw_is_published(rig, monkeypatch):
    """No camera after the first (a still EXE): every fitted idle re-bake of a visible tile is followed by a redraw of
    camera 1 that is drawn and published (the rule leaves nothing out once no new camera came for 50 ms); the fit is on
    (C5_RENDER_BAKE_FIT=2) so the re-bakes are fitted slices."""
    p, _ = start(rig, monkeypatch, None, fit="2")
    rig.wait_residency(rebaked, p=p)
    d0 = rig.frame.server()["drawsTotal"]
    rig.wait_next_second(p, n=2)
    assert rig.stop(p) == 0, rig.stdout()[-2000:]
    t = rig.text()
    assert "redraws: a redraw of a camera already published is left out under lockstep while a new camera came within 50 ms" in t
    assert "LOUD: redraws" not in t, t[:3000]
    assert re.search(r"residency fit 1s: mode=2 ", t), t[-3000:]   # the slices were fitted
    s, line = fx.summary(rig.stdout())
    assert s["exceptions"] == 0 and s["state"] == "STOPPED", line
    srv = rig.frame.server()
    assert srv["lastDrawnFrameId"] == 1, srv                        # one camera only
    assert s["redraws drawn"] >= 1 and s["draws"] == 1 + s["redraws drawn"], line   # the new pictures published
    assert s["draws"] == s["published"], line
    # the re-bakes' pictures: the redraws drawn after the residency showed every re-bake done (the still EXE's dirty
    # scene published, not left owing to a camera that never comes)
    assert srv["drawsTotal"] >= d0 >= 2, (d0, srv)
    last = fx.residency_lines(t)[-1]
    assert last["rebakes"] > 0 and last["pending"] == 0, last


@pytest.mark.parametrize("arm", ["default", "drawn"])
def test_still_camera_under_lockstep_skips_redraws(rig, monkeypatch, arm):
    """The same re-bakes while the composite publishes a new frame of the same view at 60 Hz (the EXE at rest): by default
    the redraws of a camera already published are left out (counted) and every camera is still drawn, the last one
    included; with C5_RENDER_REDRAW_DRAWN=1 none is left out and the redraws are drawn as before 0899."""
    p, cam = start(rig, monkeypatch, "1" if arm == "drawn" else None)
    with Cameras(rig, cam) as cams:
        rig.wait_residency(rebaked, p=p)
        rig.wait_next_second(p, n=1)
    last_f = cams.f - 1
    # the last camera's draw (no newer camera comes)
    t_end = time.time() + 30
    while rig.frame.server()["lastDrawnFrameId"] < last_f and time.time() < t_end:
        time.sleep(0.05)
    srv = rig.frame.server()
    assert rig.stop(p) == 0, rig.stdout()[-2000:]
    t = rig.text()
    s, line = fx.summary(rig.stdout())
    assert s["exceptions"] == 0 and s["state"] == "STOPPED", line
    assert srv["lastDrawnFrameId"] == last_f, (srv, last_f)
    last = fx.residency_lines(t)[-1]
    assert last["rebakes"] > 0, last
    lines = redraw_lines(t)
    assert lines, t[-3000:]
    if arm == "default":
        assert "TEST ONLY C5_RENDER_REDRAW_DRAWN" not in t, t[:3000]
        assert s["redraws skipped"] >= 1, line
        assert 0 < max(d["tot_skipped"] for d in lines) <= s["redraws skipped"], (lines[-1], line)
    else:
        assert "every redraw of a camera already published is drawn (TEST ONLY C5_RENDER_REDRAW_DRAWN=1" in t, t[:3000]
        assert s["redraws skipped"] == 0 and s["redraws drawn"] >= 1, line
    # every camera drawn once at least: draws = cameras drawn + redraws drawn; no camera lost to a skip
    assert s["draws"] - s["redraws drawn"] <= last_f, line
    assert s["cameras skipped"] + (s["draws"] - s["redraws drawn"]) == last_f, line
    # the tap-or-camera first wake was timed (no <base>.Tap in this rig: camera wakes only)
    assert any(d["cam_n"] > 0 for d in lines), lines[-3:]


def test_bad_value_is_loud_and_the_default_stays(rig, monkeypatch):
    """C5_RENDER_REDRAW_DRAWN=yes: one LOUD line, the default (redraws left out under lockstep) stays."""
    p, _ = start(rig, monkeypatch, "yes")
    rig.wait_log(r"LOUD: redraws: C5_RENDER_REDRAW_DRAWN is not 0 or 1: the default is used", p=p)
    assert rig.stop(p) == 0, rig.stdout()[-2000:]
    t = rig.text()
    assert "redraws: a redraw of a camera already published is left out under lockstep" in t, t[:3000]
    assert "TEST ONLY C5_RENDER_REDRAW_DRAWN=1" not in t
