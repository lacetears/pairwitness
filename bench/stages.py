"""Compare three deterministic group shapes and one known greedy failure."""
from pathlib import Path
import statistics
import subprocess
import sys
import tempfile


def report(name, a, b):
    def run():
        return list(map(float, subprocess.check_output([sys.argv[1], a, b]).split()))
    run()
    samples = [run() for _ in range(21)]
    print(name, *[round(statistics.median(col), 4) for col in zip(*samples)])


print("shape read_ms index_ms solve_ms allocations edges matches cost greedy greedy_cost alt_pairs")
with tempfile.TemporaryDirectory() as d:
    path = Path(d, "batch.csv")
    for name, groups in [("independent",[1]*2000), ("balanced",[20]*100),
                         ("skew",[190]+[1]*1810)]:
        with path.open("w") as f:
            f.write("id,currency,amount_minor,date,reference\n")
            for currency_group, count in enumerate(groups,1):
                for i in range(count):
                    f.write(f"a{currency_group}_{i},USD,{currency_group},2026-04-01,\n")
        report(name,path,path)
report("verified","examples/ledger.csv","examples/verified.csv")
