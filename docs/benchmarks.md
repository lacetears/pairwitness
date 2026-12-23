# Performance measurements

Measured December 15, 2026 on one Apple M3, 8 logical processors, 8 GiB RAM, macOS 27.3 arm64, Apple Clang 21.0.0 with C++20 and -O3, Python 3.14.8. Solver revision b2709cc. Synthetic data, local files and no external services. Run `make bench` with the release flags in the Makefile.

## Complete process

Each row below summarizes 100 launches after one warm-up. Both exports use the same generated data. Each amount group contains k rows per side on three repeating calendar days. There are g × k² eligible pairs. The parent uses a monotonic nanosecond clock and captures stdout, including launch, input, computation and JSON transfer. It checks a SHA-256 digest after timing each invocation. p50 is the median and higher percentiles use nearest rank. CPU is mean child user plus system time. Peak RSS is the maximum child resident set including warm-up reported by getrusage on this platform.

| Groups × k | Eligible pairs | Workers | p50 ms | p95 ms | p99 ms | CPU ms | Peak MiB |
|---|---:|---:|---:|---:|---:|---:|---:|
| 10,000 × 1 | 10,000 | 1 | 15.976 | 16.389 | 16.979 | 14.882 | 7.92 |
| 100 × 20 | 40,000 | 1 | 23.672 | 24.345 | 24.683 | 22.552 | 4.78 |
| 100 × 20 | 40,000 | 4 | 21.538 | 22.549 | 22.839 | 26.444 | 5.11 |
| 1 × 200 | 40,000 | 1 | 34.345 | 35.099 | 35.704 | 33.174 | 7.41 |

The first median corresponds to about 626,000 matched pairs per second for this specific batch. The grouped reports had identical digests at one and four workers. Four workers reduced wall time by about 9% and raised CPU consumption by about 17%. Input, validation and output remain serial. One dense group offers no independent work. With 100 observations the 99th percentile is sensitive to individual delays.

## What changed

At 8bc2f55 the solver built a shared network even for independent singletons. A Clang instrumentation profile counted approximately 3 million inner arc visits and 2 million price updates for 1,000 pairs. After partitioning and the forced singleton shortcut, the same input bypassed both loops. Across 15 launches per version the median fell from 25.755 ms to 3.271 ms, and peak RSS changed from 2.64 to 2.23 MiB. Both output digests started with 5cf92134a5ff. This is a favorable case for the shortcut. The earlier network refused 2,500 independent pairs. The partitioned one succeeded.

Run these commands from a Git checkout with the original history. The profile script requires matching Clang, llvm-profdata and llvm-cov. Each profile prints a temporary directory containing its annotated source. The profile counts executions, not time spent inside each loop.

```sh
make
mkdir -p build/before
git archive 8bc2f55 | tar -x -C build/before
make -C build/before
python3 bench/batch.py build/before/build/pairwitness --groups 1000 --runs 15
python3 bench/batch.py build/pairwitness --groups 1000 --runs 15
(cd build/before && sh ../../bench/profile.sh)
sh bench/profile.sh
```

## Dense classification baseline

The in-process benchmark builds a complete 20 × 20 graph. Edge cost is the absolute difference between endpoint indices modulo five, taking each remainder first. All 400 labels must agree. The fast path solves once. The comparison forbids each selected edge or forces each unselected edge by excluding its endpoints and adding its contribution back. It uses the same full solver for each constrained graph, including validation and unused classification work. This is a reproducible simple baseline, not an optimized objective-only implementation.

After one warm-up per method, 30 runs gave a 50.58 μs median and 52.75 μs p95 for one solve, versus 17,699.8 μs median and 18,400.2 μs p95 for repeated solving. These times exclude files and rendering. The separate NetworkX check tests correctness with a different optimizer. Do not extrapolate these ratios to live exports, unrelated solvers or larger dense graphs.

## Validation on a clean build

A second checkout at e90db9c produced the same full report hashes on all four workloads. Median times in table order were 19.099, 26.935, 24.847 and 37.834 ms. For the grouped case the four-worker p99 was 30.661 ms, above the one-worker 29.324 ms. The 1,000-group before and after medians were 30.344 and 4.273 ms. The in-process medians were 47.81 and 20,254.9 μs. Treat small differences as machine-dependent.

## Skew, allocations and the greedy control

Run `make stages`. The instrumented executable reads two identical 2,000-row exports, with all dates equal and one worker. Each median covers 21 processes after one warm-up. The clock starts inside the program. Reading includes validation. Indexing includes candidate generation. Solving includes a request for edge zero. The counter covers calls to ordinary scalar C++ operator new during the solve only. It excludes direct malloc and aligned allocation and adds overhead. Results exclude JSON rendering.

| Group sizes | Edges | Read ms | Index ms | Solve ms | Allocation calls | Alternative pairs |
|---|---:|---:|---:|---:|---:|---:|
| 2,000 singletons | 2,000 | 1.285 | 0.664 | 0.125 | 4,020 | 0 |
| 100 groups of 20 | 40,000 | 1.255 | 0.479 | 4.662 | 77,439 | 2,000 |
| One group of 190 plus 1,810 singletons | 37,910 | 1.280 | 0.758 | 15.290 | 13,228 | 2,000 |

The skewed batch has fewer edges and allocations than the balanced case but much more work in a single network. Allocation count alone does not explain solve time. A full witness can include many unchanged pairs. On the verified example the input-order greedy control chose two pairs at zero days. The optimizer chose three pairs at two days, winning on the first objective.
