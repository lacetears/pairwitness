"""Capture the example commands and their actual output as a local asciicast v2."""
import json
from pathlib import Path
import subprocess
import time


def capture():
    start = time.monotonic()
    yield {"version": 2, "width": 96, "height": 30, "title": "An ambiguous pair and its resolution"}
    for name in ("bank","verified"):
        cmd = ["build/pairwitness","examples/ledger.csv",f"examples/{name}.csv","--witness","A","X"]
        yield [time.monotonic()-start,"o","$ "+" ".join(cmd)+"\r\n"]
        result = json.loads(subprocess.check_output(cmd))
        for row in result["pairs"]:
            yield [time.monotonic()-start,"o",
                   "{left}  {right}  {days} days  {status:10}  selected={selected}\r\n".format(**row)]
        yield [time.monotonic()-start,"o",f"Disputed pair: {result['witness']}\r\n\r\n"]
        time.sleep(3)
    yield [time.monotonic()-start,"o","$ "]


if __name__ == "__main__":
    Path("docs/demo.cast").write_text("".join(json.dumps(x)+"\n" for x in capture()))
