"""Time local file processing with a fixed distribution of independent groups."""
import argparse
import hashlib
import math
from pathlib import Path
import resource
import statistics
import subprocess
import sys
import tempfile
import time

p = argparse.ArgumentParser()
p.add_argument("binary")
p.add_argument("--groups", type=int, default=10000)
p.add_argument("--size", type=int, default=1)
p.add_argument("--runs", type=int, default=25)
p.add_argument("--workers", type=int, default=1)
args = p.parse_args()
with tempfile.TemporaryDirectory() as directory:
    path = Path(directory, "records.csv")
    with path.open("w") as f:
        f.write("id,currency,amount_minor,date,reference\n")
        for i in range(args.groups * args.size):
            f.write(f"r{i},USD,{i//args.size+1},2026-01-{1+i%3:02d},\n")
    command = [args.binary, str(path), str(path), "--threads", str(args.workers)]
    expected = hashlib.sha256(subprocess.check_output(command)).digest()
    samples = []
    def cpu():
        r = resource.getrusage(resource.RUSAGE_CHILDREN)
        return r.ru_utime + r.ru_stime
    start_cpu = cpu()
    for _ in range(args.runs):
        start = time.perf_counter_ns()
        data = subprocess.check_output(command)
        samples.append((time.perf_counter_ns() - start) / 1e6)
        if hashlib.sha256(data).digest() != expected:
            raise RuntimeError("different report across runs")
    ms_cpu = (cpu() - start_cpu) * 1000 / args.runs
    samples.sort()
    def percentile(pct):
        return samples[math.ceil(len(samples)*pct) - 1]
    peak = resource.getrusage(resource.RUSAGE_CHILDREN).ru_maxrss
    print(f"groups={args.groups} size={args.size} workers={args.workers} runs={args.runs}",
          f"p50_ms={statistics.median(samples):.3f} p95_ms={percentile(.95):.3f}",
          f"p99_ms={percentile(.99):.3f} mean_cpu_ms={ms_cpu:.3f}",
          f"peak_MiB={peak/(1048576 if sys.platform=='darwin' else 1024):.2f}",
          f"sha256={expected.hex()}")
