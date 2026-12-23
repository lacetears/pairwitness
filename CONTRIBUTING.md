# Contributing and validation

Use synthetic records only. Start with a small failing example. Changes to eligibility must describe both a newly admitted edge and a newly excluded edge or explain why one direction is unaffected. For solver changes include an objective and a counterexample. Never use timing assertions as correctness tests.

## Checks

From a clean checkout, use GNU Make, Python 3.11 or later and a C++20 toolchain. The test executables use the same compile flags as the library. Select another build directory when changing flags. The sanitizer and analyzer commands below use Clang.

```sh
make -j2 test demo
make analyze
make -j2 asan CXX=clang++
make -j2 tsan CXX=clang++
make bench
```

The graph suite uses independent enumeration of all 19,683 absent/zero/one 3 × 3 graphs plus 600 seeded graphs. It checks every flexible witness on these graphs, invalid inputs and concurrent component processing. The CLI suite checks real file ingestion, malformed input, reference rules, limits, example reports and indexed search against nested loops. The thread sanitizer runs the graph suite. The address and undefined behavior sanitizers run both. The workflow checks ordinary tests, demo, analysis and memory safety on Linux. A successful local run does not establish hosted status.

## Optional independent optimizer

Install the pinned test dependency in an isolated environment. There are no third-party runtime packages. Keep dependency changes separate and recheck the source and hash of the wheel when updating it.

```sh
python3 -m venv .venv
.venv/bin/python -m pip install --require-hashes -r tests/oracle-requirements.txt
.venv/bin/python tests/networkx_check.py build/pairwitness
```

The independent check assigns negative day costs as weights and asks NetworkX for maximum cardinality. It then forbids or forces individual edges. This tests classification independently of the production optimizer. Candidate construction is checked separately by the CLI suite.

## Interpreting failures

Exit 2 means the request or input is outside the supported contract. Check the exact header, row ID uniqueness, units and [resource limits](docs/design.md). Exit 1 indicates a read, write or internal failure. Discard incomplete output, preserve a synthetic reproduction, compiler version and command line, then rerun the appropriate suite. If changing demo data, regenerate the compact replay with `python3 tests/record.py` and review the diff. See [development issues](docs/issues.md) for prior failures and follow-up work.
