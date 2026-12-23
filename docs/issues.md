# Development issues

## PW-1 · Disconnected rows share one expensive network

Reported during CLI integration. The initial network checks its size against the per-component cap before partitioning. More than 4,096 total rows can be refused even if every amount is unique. Reproduce with 2,500 independent ledger and bank pairs. Require a complete report without relaxing the connected-component bounds, plus identical single-worker and multi-worker results.

## PW-2 · Hosted verification

The local toolchain can check the source and workflow commands. Track the hosted build at the release revision in GitHub issue 1.

### PW-1 resolution

Reproduced the refusal on 2,500 independent pairs at 8bc2f55. Apply component bounds during disjoint-set construction and edge grouping. Added a 10,000-pair concurrency regression and separate vertex and edge cap tests. The single-worker and 2, 4, 8 and 32 worker reports agree in the graph suite.

### PW-2 verification

The hosted Linux job passed at e90db9c, run 49627868286. A clean local checkout repeated the tests and produced identical report hashes. Verify subsequent changes against the new head before tagging.
