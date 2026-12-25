"""The RE2 trace diff (tools/trace/re2_trace_diff.py) without the port: a stand-in for the reference program
prints the lines the real one would, and the diff must sort them as it would the port's."""
import os
from pathlib import Path
import stat
import sys
import tempfile
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools" / "trace"))   # the diff
import re2_trace_diff as diff


def oracle(folder, lines, code=0):
    """A stand-in reference program that prints `lines` and exits with `code`."""
    path = os.path.join(folder, "oracle.py")
    with open(path, "w") as f:
        f.write("#!" + sys.executable + "\nimport sys\n")
        for line in lines:
            f.write(f"print({line!r})\n")
        f.write(f"sys.exit({code})\n")
    os.chmod(path, os.stat(path).st_mode | stat.S_IEXEC)
    return path


class TraceDiffTests(unittest.TestCase):
    def setUp(self):
        self.dir = tempfile.TemporaryDirectory()
        self.addCleanup(self.dir.cleanup)

    def run_lines(self, lines, code=0):
        return diff.compare(oracle(self.dir.name, lines, code), "trace.bin")

    def test_known_and_new(self):
        # Message_on (0x2B) leaves the player busy in the port and not in RE-Play: a known reason. A work
        # member that differs with no such command is new, and counted once per room and field.
        r = self.run_lines([
            "diff\t1:00\t5\tflag 1:19\t0\t0\t1\t2B\t0:2B@10",
            "diff\t1:00\t6\twork 3 member 7\t0\t4\t5\t01\t0:01@20",
            "diff\t1:00\t7\twork 3 member 7\t4\t4\t6\t01\t0:01@20",
            "ran\t2B\t3", "ran\t01\t9",
            "done\t100\t3\t0"])
        self.assertIsNone(r.error)
        self.assertEqual(r.done, (100, 3, 0))
        self.assertEqual(r.known["message busy"], 1)
        self.assertEqual(list(r.new), [("1:00", "work 3 member 7")])
        self.assertEqual(len(r.new[("1:00", "work 3 member 7")]), 2)
        self.assertEqual(r.ran, {0x2B: 3, 0x01: 9})

    def test_voice_wait(self):
        # Xa_on (0x59): RE-Play's Wsleep ends at once, so its task is one command on where the port waits
        r = self.run_lines(["diff\t1:00\t5\ttask 2 position\t0\t17\t16\t59 0C\t2:0C@10", "done\t1\t1\t0"])
        self.assertEqual(r.known["voice wait"], 1)
        self.assertFalse(r.new)

    def test_failed_and_broken(self):
        r = self.run_lines(["fail\t1:01\t3\tcommand 7F\t0x40", "done\t5\t0\t1"])
        self.assertEqual(r.failed[("1:01", "command 7F", "0x40")], 1)
        self.assertEqual(self.run_lines(["broken\tnot a trace"]).error, "not a trace")
        self.assertIn("stopped", self.run_lines([], code=3).error)

    def test_every_known_reason_is_named(self):
        names = [name for name, why, fits in diff.KNOWN]
        self.assertEqual(len(names), len(set(names)))
        self.assertTrue(all(why for name, why, fits in diff.KNOWN))


if __name__ == "__main__":
    unittest.main()
