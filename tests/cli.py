"""Exercise the installed interface through a subprocess, including errors."""
import json
from pathlib import Path
import random
import os
import signal
import time
import errno
import subprocess
import sys
import tempfile
import unittest

BINARY = Path(sys.argv.pop(1)).absolute()
HEADER = "id,currency,amount_minor,date,reference\n"
A = "examples/ledger.csv"
B = "examples/bank.csv"


def run(*args, code=0):
    r = subprocess.run([BINARY, *args], capture_output=True, timeout=30)
    if r.returncode != code or (code and (r.stdout or not r.stderr)):
        raise AssertionError((args, r.returncode, r.stderr, r.stdout[:100]))
    return r.stdout


class Batch(unittest.TestCase):
    def setUp(self):
        d = tempfile.TemporaryDirectory()
        self.addCleanup(d.cleanup)
        self.a = Path(d.name, "left.csv")
        self.b = Path(d.name, "right.csv")

    def test_demo(self):
        r = json.loads(run(A, B, "--witness", "A", "X"))
        self.assertEqual((r["matched"], r["cost_days"]), (3, 2))
        self.assertEqual(r["unmatched_left"], ["D"])
        self.assertEqual([p["status"] for p in r["pairs"]], ["sometimes"]*4 + ["always"])
        self.assertEqual(r["witness"]["alternative"],
                         [{"left": i, "right": j} for i, j in zip("ABC", "YXZ")])
        s = json.loads(run(A, "examples/verified.csv", "--witness", "A", "X"))
        self.assertEqual(s["witness"]["status"], "never")
        self.assertIsNone(s["witness"]["alternative"])
        self.assertEqual([p["status"] for p in s["pairs"]], ["never"] + ["always"]*3)

    def test_check_counts(self):
        self.assertEqual(json.loads(run(A, B, "--check")), {
            "ledger_rows": 4, "bank_rows": 3, "candidates": 5,
            "ledger_without_candidate": 1, "bank_without_candidate": 0,
        })
        summary = json.loads(run(A, B, "--days", "0", "--check"))
        self.assertEqual((summary["candidates"], summary["ledger_without_candidate"],
                          summary["bank_without_candidate"]), (2, 2, 1))
        run(A, B, "--check", "--witness", "A", "X", code=2)
        run(A, B, "--check", "--threads", "2", code=2)
        run(A, B, "--check", "--check", code=2)

    def test_check_privacy(self):
        row = "privateID,USD,123456789,2024-02-29,secretRef"
        self.a.write_text(HEADER+row)
        before = self.a.read_bytes()
        summary = json.loads(run(self.a, self.a, "--check"))
        self.assertTrue(all(type(v) is int for v in summary.values()))
        self.assertEqual(self.a.read_bytes(), before)
        self.b.write_text(HEADER+row.replace("2024", "2023"))
        failure = subprocess.run([BINARY, self.a, self.b, "--check"],
                                 capture_output=True, timeout=10)
        self.assertEqual((failure.returncode, failure.stdout, failure.stderr),
                         (2, b"", b"bank line 2 invalid date\n"))
        run(self.a, "missing-file", "--check", code=1)

    def test_check_unmatched_is_different(self):
        self.a.write_text(HEADER+"A,GBP,1,2026-02-01,\nB,GBP,1,2026-02-01,")
        self.b.write_text(HEADER+"X,GBP,1,2026-02-01,")
        self.assertEqual(json.loads(run(self.a,self.b,"--check"))["ledger_without_candidate"], 0)
        self.assertEqual(len(json.loads(run(self.a,self.b))["unmatched_left"]), 1)

    def test_options(self):
        self.assertIn(b"--days", run("--help"))
        run(code=2)
        run(self.a, B, code=1)
        for bad in ["--days -1", "--days 366", "--days 0 --days 1", "--threads 0",
                    "--threads 33", "--threads 1.5", "--witness A", "--witness B Z",
                    "--unknown 1", "--days 999999999999999999"]:
            run(A, B, *bad.split(), code=2)

    def test_input(self):
        self.a.write_text(HEADER)
        self.assertEqual(json.loads(run(self.a, self.a))["matched"], 0)
        good = "row,GBP,-9223372036854775808,2024-02-29,"
        self.a.write_bytes((HEADER.replace("\n","\r\n")+good).encode())
        self.assertEqual(json.loads(run(self.a, self.a))["matched"], 1)
        for row in ["", good+"\n"+good, good.replace("2024","2023"),
                    good.replace("2024","0000"), good.replace("GBP","gbp"),
                    good.replace("5808","5809"), good.replace("5808","580.8"),
                    good.replace("row",""), good+"a,b", good+"a"*65, good+"\x00",
                    good+'"', good+"é", good+"\r", "x"*513]:
            self.a.write_bytes((HEADER + row + ("\n" if not row else "")).encode())
            run(self.a, B, code=2)
        for data in ["", "wrong\n", " " + HEADER]:
            self.a.write_text(data)
            run(self.a, B, code=2)

    def test_window(self):
        self.a.write_text(HEADER+"a,GBP,1,2024-02-28,foo\n")
        self.b.write_text(HEADER+"x,GBP,1,2024-03-01,\ny,GBP,1,2024-02-28,bar\n")
        for window, count in [(1,0), (2,1)]:
            r = json.loads(run(self.a, self.b, "--days", str(window)))
            self.assertEqual(r["matched"], count)
            self.assertEqual(r["cost_days"], 2*count)

    def test_generated_eligibility(self):
        gen = random.Random(825)
        def generate(path):
            rows = [(str(i), gen.choice(["USD","GBP"]), gen.randrange(-2,3),
                     gen.randrange(1,31), gen.choice(["","m","n"])) for i in range(120)]
            path.write_text(HEADER + "".join(f"{i},{c},{v},2026-04-{d:02d},{r}\n"
                                             for i,c,v,d,r in rows))
            return rows
        left, right = generate(self.a), generate(self.b)
        expected = [(a,b,abs(x-y)) for a,c,v,x,m in left for b,d,w,y,n in right
                    if (c,v)==(d,w) and abs(x-y)<=3 and (not m or not n or m==n)]
        r = run(self.a, self.b)
        self.assertEqual(r,run(self.a, self.b,"--threads","4"))
        self.assertEqual([(e["left"],e["right"],e["days"]) for e in json.loads(r)["pairs"]],
                         expected)

    @unittest.skipUnless(os.name == "posix", "requires FIFO and SIGKILL")
    def test_interruption(self):
        # Opening the write end synchronizes with the child waiting for rows.
        os.mkfifo(self.a)
        with subprocess.Popen([BINARY, self.a, B], stdout=subprocess.PIPE) as child:
            deadline = time.monotonic()+10
            while True:
                try:
                    writer = os.open(self.a, os.O_WRONLY | os.O_NONBLOCK)
                    break
                except OSError as error:
                    if error.errno != errno.ENXIO or time.monotonic() >= deadline:
                        child.kill()
                        raise
                    time.sleep(0.01)
            with os.fdopen(writer, "w") as stream:
                stream.write(HEADER)
                stream.flush()
                child.kill()
                output, _ = child.communicate(timeout=5)
            self.assertEqual(child.returncode, -signal.SIGKILL)
            self.assertEqual(output, b"")
        self.assertEqual(json.loads(run(A,B))["matched"], 3)

    def test_row_limit(self):
        with self.a.open("w") as f:
            f.write(HEADER)
            for i in range(200000):
                f.write(f"{i},JPY,1,2025-01-01,\n")
        self.b.write_text(HEADER)
        self.assertEqual(len(json.loads(run(self.a,self.b))["unmatched_left"]),200000)
        run(self.a,B,code=2)

    def test_limits(self):
        def fill(path, count, ref):
            path.write_text(HEADER+"".join(f"{i},GBP,1,2024-01-01,{ref}\n"
                                           for i in range(count)))
        fill(self.a, 317, "")
        run(self.a,self.a,code=2)
        fill(self.a, 708, "")
        run(self.a,self.a,code=2)
        fill(self.a, 3200, "a")
        fill(self.b, 3200, "b")
        run(self.a,self.b,code=2)


if __name__ == "__main__":
    unittest.main()
