"""Read the pending player menu or atomically answer it by sequence and 1-based option number."""
import argparse
import json
import os
from pathlib import Path
import sys
import tempfile
import time


def pending(run):
    # The host never publishes the next menu until the previous one was consumed.
    requests = run.glob('request-*.json')
    path = max(requests, default=None, key=lambda p: int(p.stem.split('-')[1]))
    if path is None:
        return None
    request = json.loads(path.read_bytes())
    if (run / f"reply-{request['seq']}.txt").exists():
        return None
    return request


def answer(run, seq, choice):
    menu = pending(run)
    if menu is None or menu['seq'] != seq:
        raise ValueError('no matching pending decision')
    if not 1 <= choice <= len(menu['options']):
        raise ValueError('option outside the current menu')
    with tempfile.NamedTemporaryFile(dir=run, delete=False) as f:
        f.write(str(choice).encode('ascii'))
    try:
        # Atomic and exclusive on Windows, including two controllers racing.
        os.rename(f.name, run / f'reply-{seq}.txt')
    finally:
        Path(f.name).unlink(missing_ok=True)


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument('folder', type=Path, help='session folder printed at launch')
    ap.add_argument('--pick', nargs=2, type=int, metavar=('SEQ', 'CHOICE'))
    ap.add_argument('--wait', type=float, default=15, help='seconds to wait for the next menu')
    args = ap.parse_args()
    run = args.folder / 'run'
    try:
        if args.pick:
            answer(run, *args.pick)
        deadline = time.monotonic() + args.wait
        while True:
            menu = pending(run)
            if menu:
                print(json.dumps(menu))
                return 0
            if (run / 'server-report.txt').is_file():
                print(json.dumps({'finished': True, 'folder': str(args.folder)}))
                return 0
            if time.monotonic() >= deadline:
                raise ValueError('no menu yet, check the launcher and retry without --pick')
            time.sleep(0.05)
    except (OSError, ValueError) as exc:
        print(str(exc), file=sys.stderr)
        return 1


if __name__ == '__main__':
    sys.exit(main())
