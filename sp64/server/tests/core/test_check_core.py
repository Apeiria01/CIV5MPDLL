"""Offline checks for the pass/fail contract. No DLL or release descriptor needed."""
from pathlib import Path
import sys
import tempfile
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
from check_core import verify  # noqa: E402


class CheckCore(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.run = Path(tmp.name) / 'run'
        self.run.mkdir()
        self.report = self.run / 'server-report.txt'
        self.good = ('server: run test, slot decode problems 0, target turn 118\n'
                     'result: passed; turns 117 -> 118 (1 played); Lua errors 0\n'
                     'net loopback: queued 12, delivered 12, undelivered 0 (ok)\n')
        self.report.write_text(self.good)
        (self.run / 't000-summary.txt').write_text('turn 117, map 80x52\n')
        self.final = self.run / 'final-summary.txt'
        self.final.write_text('turn 118, map 80x52\n')

    def test_exact_turn(self):
        result = verify(self.run, 0, 117, 1)
        self.assertEqual((result['start'], result['end']), (117, 118))
        self.assertEqual(len(result['summary_sha256']), 64)

    def test_idle_update_overshoot(self):
        self.final.write_text('turn 119, map 80x52\n')
        with self.assertRaisesRegex(ValueError, 'got 117 -> 119'):
            verify(self.run, 0, 117, 1)

    def test_human_end_orders_and_reopened_turn(self):
        manual = 'PLAYER: reopened turn 117\nPLAYER: end turn 117\n'
        for lines in ('', manual * 2, manual + 'Game.SetAIAutoPlay(1, 0)\n'):
            self.report.write_text(self.good + lines)
            with self.assertRaisesRegex(ValueError, 'manual end'):
                verify(self.run, 0, 117, 1, player=True)
        self.report.write_text(self.good + manual)
        self.assertFalse(verify(self.run, 0, 117, 1, player=True)['game_over'])

    def test_elimination_is_terminal_only_in_player_mode(self):
        self.report.write_text(self.good.replace('passed', 'game_over') + 'PLAYER: end turn 117\n'
                               'GAME OVER at turn 118: winner team -1, victory type -1\n')
        with self.assertRaises(ValueError):
            verify(self.run, 0, 117, 5)
        result = verify(self.run, 0, 117, 5, player=True)
        self.assertTrue(result['game_over'])
        self.assertEqual(result['end'], 118)

    def test_incomplete_run(self):
        for field in ('slot decode problems 0', 'Lua errors 0', 'undelivered 0', 'result: passed'):
            with self.subTest(field=field), self.assertRaises(ValueError):
                self.report.write_text(self.good.replace(field, 'bad'))
                verify(self.run, 0, 117, 1)
        self.report.write_text(self.good)
        self.final.unlink()
        with self.assertRaisesRegex(ValueError, 'final-summary'):
            verify(self.run, 0, 117, 1)

    def test_failure_reason(self):
        self.report.write_text('FAILED: bad treasury balance\n')
        with self.assertRaisesRegex(ValueError, 'bad treasury balance'):
            verify(self.run, 2, 117, 1)


if __name__ == '__main__':
    unittest.main()
