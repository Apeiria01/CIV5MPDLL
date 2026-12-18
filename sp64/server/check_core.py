"""Run an isolated SP64 core regression on Windows. Print one JSON result and exit 0 only on success."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import shutil
import struct
import subprocess
import sys
import tempfile
import time

HERE = Path(__file__).resolve().parent
TINY = HERE / 'specs' / 'continents-tiny-fixed-seed.json'


def digest(path):
    with path.open('rb') as f:
        return hashlib.file_digest(f, 'sha256').hexdigest()


def read(path):
    return path.read_text(encoding='utf-8', errors='replace') if path.is_file() else ''


def summary_turn(path):
    m = re.match(r'turn (\d+), map \d+x\d+', read(path))
    if not m:
        raise ValueError(f'missing or invalid {path.name}')
    return int(m[1])


def verify(run, rc, start, steps, *, player=False):
    """Use the actual DLL summaries. The server's result line can quote the requested target."""
    report = read(run / 'server-report.txt')
    if rc:
        why = [s for s in report.splitlines() if s.startswith('FAILED:')]
        if not why:
            output = read(run.parent / 'launcher.log').splitlines()
            why = [s.strip() for s in output if 'UNEXPECTED unserved' in s] or output[-2:]
        raise ValueError(f'run_server exit {rc}: ' + ' '.join(why)[:1000])
    if not re.search(r'^server: run .*, slot decode problems 0,', report, re.M):
        raise ValueError('missing or unreliable engine interface report')
    over = re.search(r'^GAME OVER at turn (\d+): winner team (-?\d+), victory type (-?\d+)', report, re.M) if player else None
    status = 'game_over' if over else 'passed'
    if not re.search(rf'^result: {status}; .*; Lua errors 0$', report, re.M):
        raise ValueError('run incomplete, early game over or Lua errors; see server-report.txt and Logs/Lua.log')
    if not re.search(r'^net loopback: .* undelivered 0 ', report, re.M):
        raise ValueError('missing or incomplete network loopback; see server-report.txt')
    before = summary_turn(run / 't000-summary.txt')
    after = summary_turn(run / 'final-summary.txt')
    target = int(over[1]) if over else start + steps
    if (before, after) != (start, target) or not start <= target <= start + steps:
        raise ValueError(f'expected turns {start} -> {start + steps}, got {before} -> {after}')
    result = dict(start=before, end=after, summary_sha256=digest(run / 'final-summary.txt'))
    if player:
        turns = [int(t) for t in re.findall(r'^PLAYER: end turn (\d+)$', report, re.M)]
        if turns != list(range(start, after)) or 'Game.SetAIAutoPlay(' in report:
            raise ValueError('missing manual end orders or unexpected autoplay')
        result['game_over'] = bool(over)
        if over:
            result.update(winner_team=int(over[2]), victory_type=int(over[3]))
    return result


def play(a, folder, result):
    run = folder / 'run'  # run_server replaces its --run directory. Never pass a caller's directory.
    core = (a.core or a.bin / 'CvGameCore_Expansion2.dll').resolve()
    for path in (core, a.bin / 'server.exe', a.db):
        if not path.is_file():
            raise ValueError(f'missing input: {path}')
    if not (a.game_dir / 'Assets').is_dir():
        raise ValueError(f'no game Assets under {a.game_dir}')
    if not all(str(p.resolve()).isascii() for p in (folder, core, a.bin, a.game_dir)):
        raise ValueError('use ASCII paths for --runs, --bin, --core and --game-dir (server uses Win32 ANSI paths)')
    result.update(core=str(core), core_sha256=digest(core), db_sha256=digest(a.db))
    start = 0
    if a.load:
        sys.path.insert(0, str(HERE / 'tools'))
        import civ5save
        save = a.load
        if save.name == str(save) and not save.is_file():
            save = (a.saves or a.db.parent.parent / 'ModdedSaves' / 'single') / save
        # Stage even a Chinese-named save under a short, ASCII, run-local name.
        local = folder / 'input.Civ5Save'
        shutil.copyfile(save, local)
        header, _ = civ5save.parse_header(local.read_bytes())
        start = header['turn']
        result.update(save=str(save), save_sha256=digest(local))
        scenario = ['--load', local]
    else:
        scenario = [a.spec or TINY]
    if a.steps < 0 or start + a.steps > 2147483647 or a.timeout <= 0:
        raise ValueError('expected a non-negative step count, 32-bit target and positive timeout')
    cmd = [sys.executable, '-B', HERE / 'run_server.py', *scenario,
           '--turns', str(start + a.steps), '--idle-updates', '0', '--dll-log-flags', '0',
           '--run', run, '--bin', a.bin, '--core', core, '--db', a.db, '--game-dir', a.game_dir,
           '--loc-db', 'none', '--save-mods', 'none', '--fail-on-unserved', '--timeout', str(a.timeout)]
    for flag, files in [('--lua-probe', a.setup), ('--lua-test', a.check)]:
        for i, source in enumerate(files):
            local = folder / f'{flag[2:]}-{i}.lua'
            local.write_text(source.read_text(encoding='utf-8-sig'), encoding='utf-8')
            cmd.extend([flag, local])
    if a.player:
        if not a.steps:
            raise ValueError('player mode requires at least one step')
        for name in ('player_options.lua', 'player.lua', 'opening.lua'):
            shutil.copyfile(HERE / name, folder / name)
        script = folder / 'controller.lua'
        script.write_text(f"local run = dofile('../player.lua')\nrun('{a.player}')\n", encoding='utf-8')
        cmd.extend(['--player-script', script, '--save-out', 'player'])
        if a.player == 'external':
            print(f'Player session: {folder}', file=sys.stderr, flush=True)
    with (folder / 'launcher.log').open('wb') as out:
        cp = subprocess.run(cmd, stdout=out, stderr=subprocess.STDOUT, env=dict(os.environ, PYTHONIOENCODING='utf-8'))
    lua = read(run / 'Logs' / 'Lua.log').splitlines()
    result['checks'] = [line.removeprefix('Main: CHECK ') for line in lua if line.startswith('Main: CHECK ')]
    errors = [line for line in lua if line.startswith('Runtime Error:')]
    if errors:
        result['lua_errors'] = errors[:3]
    result.update(verify(run, cp.returncode, start, a.steps, player=bool(a.player)))
    if a.player:
        orders = run / 'orders.jsonl'
        rows = [json.loads(line) for line in read(orders).splitlines()]
        if not rows or not all(o.get('human') is True and o.get('autoplay') == 0 and o.get('seq') == i
                               for i, o in enumerate(rows, 1)):
            raise ValueError('missing or invalid player journal')
        checkpoint = run / 'player.Civ5Save'
        if not checkpoint.is_file() or not checkpoint.stat().st_size:
            raise ValueError('missing player checkpoint')
        result.update(player=a.player, decisions=len(rows), orders=str(orders), checkpoint=str(checkpoint))


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument('--bin', type=Path, required=True, help='build_server output bin directory')
    ap.add_argument('--core', type=Path, help='override the core DLL in --bin')
    ap.add_argument('--game-dir', type=Path, required=True, help='installed game folder with Assets')
    ap.add_argument('--db', type=Path, required=True, help='Civ5DebugDatabase.db with your mod schema')
    ap.add_argument('--saves', type=Path, help='directory for bare save names (default ModdedSaves/single beside cache)')
    scenario = ap.add_mutually_exclusive_group()
    scenario.add_argument('--load', type=Path, help='save path or name under --saves')
    scenario.add_argument('--spec', type=Path, help='fixed-seed new game starting on turn 0 (default Tiny Continents)')
    ap.add_argument('--steps', type=int, default=1, help='additional turns, 0 for immediate assertions (default 1)')
    ap.add_argument('--player', choices=['external', 'opening'], help='human slot with external choices or a sample opening policy')
    ap.add_argument('--setup', type=Path, action='append', default=[], help='trusted Lua file before autoplay, repeatable')
    ap.add_argument('--check', type=Path, action='append', default=[], help='trusted Lua file after autoplay, repeatable')
    ap.add_argument('--timeout', type=int, default=120, help='server timeout in seconds')
    ap.add_argument('--runs', type=Path, default=Path(tempfile.gettempdir()), help='parent for unique run directories')
    a = ap.parse_args()
    t = time.monotonic()
    result = {'ok': False}
    try:
        a.runs.mkdir(parents=True, exist_ok=True)
        folder = Path(tempfile.mkdtemp(prefix='core-', dir=a.runs)).resolve()
        result['folder'] = str(folder)
        play(a, folder, result)
        result['ok'] = True
    except (OSError, ValueError, IndexError, struct.error) as exc:
        result['error'] = str(exc)
    result['seconds'] = round(time.monotonic() - t, 3)
    print(json.dumps(result))
    return 0 if result['ok'] else 1


if __name__ == '__main__':
    sys.exit(main())
