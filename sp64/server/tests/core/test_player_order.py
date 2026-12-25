"""Run without a game installation or compiled server."""
import json
from pathlib import Path
import sys
import tempfile
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
from player_order import answer, pending


class PlayerOrders(unittest.TestCase):
    def setUp(self):
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.run = Path(folder.name)

    def publish(self, seq):
        path = self.run / f'request-{seq}.json'
        path.write_text(json.dumps({'seq': seq, 'options': [{'kind': 'end'}]}))
        return path

    def test_out_of_date_and_invalid_choices(self):
        self.assertIsNone(pending(self.run))
        self.publish(9)
        self.publish(10)
        self.assertEqual(pending(self.run)['seq'], 10)
        for seq, choice in [(9, 1), (10, 0), (10, 2), (11, 1)]:
            with self.assertRaises(ValueError):
                answer(self.run, seq, choice)
        self.assertEqual(list(self.run.glob('reply-*')), [])

    def test_only_one_reply_per_decision(self):
        self.publish(1)
        answer(self.run, 1, 1)
        self.assertEqual((self.run / 'reply-1.txt').read_bytes(), b'1')
        self.assertIsNone(pending(self.run))
        with self.assertRaises(ValueError):
            answer(self.run, 1, 1)
        self.publish(2)
        self.assertEqual(pending(self.run)['seq'], 2)


if __name__ == '__main__':
    unittest.main()
