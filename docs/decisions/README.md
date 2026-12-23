# Accepted architecture decisions

All decisions were made on December 15, 2026.

## 0001 · A C++20 library with an offline CLI

A reviewer needs portable file processing and a reusable graph solver. A Python-only solver would simplify iteration. A database service would support shared state but require deployment and storage of private records. Choose C++20 for explicit residual memory layout, calendar types and native threads, with Python for independent tests. Use Make and the standard library to keep builds small. The consequence is more effort on range checking, memory safety and compiler portability. Revisit when callers need stable language bindings or operating a shared service.

## 0002 · Hard eligibility and a two-stage objective

A single weighted score can sacrifice a valid payment to save a day. Greedy selection depends on input order. Maximize cardinality first, then minimize integer day cost, excluding conflicting known references entirely. This gives an auditable objective with exact ties and no floating-point thresholds. An eligible edge can still be a poor business match, so report alternatives without performing settlements. Revisit when reviewers supply calibrated non-match penalties or split-payment requirements.

## 0003 · Residual cycles for global ambiguity

One assignment leaves uncertainty hidden. Enumerating every optimum explodes on equal-cost rows. Forcing or forbidding each edge and solving again is exact but repeats most work. Choose unit-capacity successive shortest paths with feasible prices, followed by strongly connected components of the zero reduced cost residual graph. The source and sink must participate for unmatched alternatives. This adds an invariant to verify in exchange for a linear classification pass. Keep repeated solves as a benchmark and independent enumeration as a correctness check. Revisit if optimization itself dominates dense workloads.

## 0004 · Split by connectivity before using threads

A graph often contains many unrelated amounts and currencies. A monolithic network repeatedly scans irrelevant edges. Concurrent augmentation on one graph would require coordinating residual capacities and prices. Use disjoint sets and solve components in isolation, with bounded workers and deterministic output positions. Setup and thread creation can hurt tiny batches, so default to one worker. Hot components remain serial. Revisit when profiling shows one component dominates.

## 0005 · Restricted CSV and bounded failure

Financial exports vary in quoting, currency scale and identifier syntax. An automatic dialect guess can change a match silently. Require an explicit normalized schema and reject unrecognized syntax. Prefer currency and amount buckets with sorted days over all-pairs scanning. An explicit comparison limit still applies when many references conflict. Fail the whole batch instead of returning partial labels. This pushes normalization upstream and can reject legitimate large datasets. Revisit when real integration examples justify a dedicated importer or external-memory algorithm.
