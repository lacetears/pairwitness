# Pairwitness engineering design

Accepted December 15, 2026 for the first local release.

## What question does it answer?

A payments engineer has one export from each of two systems. References may be missing. Several equal payments can settle close together. A greedy import that reserves the first available row may hide either a better pairing or a tie. A reviewer needs the evidence behind an association before deciding whether to investigate.

Given two finite sets of records, first match as many eligible pairs as possible. Among solutions of that size minimize the sum of absolute calendar-day differences. For every eligible edge report whether all, some or none of the optimal assignments contain it. Supply one representative optimum and, for a requested ambiguous pair, a second optimum with the opposite decision. Account for isolated records. Never authorize money movement or infer that an optimum is factual.

## Functional contract

- Supply two local files in the fixed, unquoted CSV subset below. The header is exactly `id,currency,amount_minor,date,reference`. Accept LF or CRLF and a missing final newline. Each nonempty data line has exactly five fields. No embedded commas, quotes, byte order marks or blank lines. Record IDs are unique within each file. IDs and optional references are 1 to 64 ASCII letters, digits, underscores, periods or hyphens. References may also be empty.
- Currency is a three-letter uppercase namespace supplied by the caller. Amount is signed decimal int64 in agreed minor units, with an optional minus sign. Dates are valid Gregorian YYYY-MM-DD from 0001 through 9999. Reject fractional amounts, whitespace and trailing characters. The caller is responsible for currency codes, units, time zones and deduplicating upstream events.
- Eligibility requires identical amount and currency, absolute day distance at most the window and no conflict between two nonempty references. A missing reference is a wildcard. Dates on both sides of the ledger day count. Duplicate amounts are normal. Rows are never collapsed by value.
- Invoke `pairwitness LEDGER BANK [--days N] [--threads N] [--witness LEFT RIGHT]`. Default window 3 days (0–365), one worker (1–32). Preserve input order in reports even under parallelism. Reject an absent or ineligible witness request.
- For import triage use `--check` with an optional `--days N`. It stops after candidate generation and reports only aggregate counts. Component limits and matching decisions are evaluated only during a full solve.
- In solve mode standard output is one JSON object with matched count, total cost in days, all eligible pairs with IDs, class (always, sometimes, never) and selected flag, and left and right unmatched IDs for the representative. For a witness request include the queried edge, its status and an alternative list of selected pairs covering the whole batch, or null if no alternate decision exists. Canonical selection depends on input order. Objective and classification do not.
- Exit 0 on a completed check or solved batch, 2 on invalid input or a resource limit, 1 on I/O or internal error. Diagnostics go to stderr. Never emit a partially solved batch as success. Use a temporary file and check exit status before promoting redirected output. There is no service, persistent state or required environment variable.

## Components and data flow

```mermaid
flowchart LR
    A[Two CSV files] --> B[Validate and assign row indices]
    B --> C[Amount and currency buckets sorted by day]
    C --> D[Candidate edges and connected components]
    D --> E[Bounded worker pool]
    E --> F[Minimum cost maximum flow]
    F --> G[Zero reduced cost cycles]
    G --> H[Pair labels and optional changed assignment]
    H --> I[Stable merge and JSON]
```

The library accepts a bipartite graph of integer vertex counts and unique (left, right, cost) edges. It returns one decision per input edge, cardinality, cost and optional alternative edge indices. All vertex indices are zero-based within their side. No shared global solver state. Separate CSV logic from the graph API so synthetic weighted tests can bypass the date model. The CLI owns file reads, lookup of the requested IDs and rendering. The graph library owns validation, partitioning, scheduling and solution integrity.

```mermaid
sequenceDiagram
    participant U as Reviewer
    participant C as CLI
    participant S as Solver
    participant W as Component worker
    U->>C: Files and disputed pair
    C->>S: Validated graph and edge index
    S->>W: Independent component
    W->>W: Augment until no path exists
    W->>W: Classify residual arcs
    opt Disputed edge can change
        W->>W: Find return path and toggle cycle
    end
    W-->>S: Local decisions or failure
    S->>S: Merge in original order and verify alternative
    S-->>C: Result or exception
    C-->>U: JSON or diagnostic with nonzero exit
```

## Reliability and operating limits

One process, repeatable inputs, no remote calls. Limit total vertices to 200,000 and edges to 500,000, per component to 4,096 vertices and 100,000 edges. Bound date-window comparisons at 10 million and reject lines longer than 512 bytes. Reject oversized jobs with counts or bounds before solving. These thresholds limit accidental work, not a guarantee of a wall-clock deadline. One dense component can dominate the batch. Apply external CPU and memory limits to untrusted workloads. A worker failure must propagate to the caller after all threads join. No detached work.

Inputs and outputs may be sensitive. Use synthetic fixtures only in source control. Diagnostics should name the file side and field or line without echoing financial values. Do not log rows or open network ports. A missing file, truncated input, malformed record or conflicting duplicate ID requires a corrected export. Resource refusal requires smaller independent partitions by amount and currency or a reviewed limit change. Never split one connected component to fit memory. After interruption discard redirected output and rerun from the same immutable exports.

## Performance, tests and completion

Initial objectives on a development laptop are a median below one second for 10,000 independent single-pair records, faster exact classification than re-solving per edge on a dense 20-by-20 graph, and identical output for one and four workers. Report misses honestly. Measure construction, solve, end-to-end time, memory and CPU separately where available. Parallelize independent components only. No promises about financial accuracy, live traffic or distributed execution.

1. Define contracts, architecture and [decisions](decisions/README.md).
2. Build the graph engine and exact forced/forbidden baseline. Check hand-worked examples and a separate exhaustive oracle, including unmatched vertices.
3. Add input validation, indexed candidate generation, JSON and witness requests. Test the actual executable and invalid inputs.
4. Profile, partition, add bounded concurrency, verify determinism, exercise limits, run race and memory diagnostics and repeat benchmarks.
5. Package examples, operating instructions, reproducible checks, CI workflow and release notes. Review from a clean checkout and retain evidence.

Completion requires no known wrong labels or invalid alternatives, independent oracle agreement, a tested CLI, documented limits and measured comparisons with fixed workloads. Record hosted CI separately from local validation and gate external release on approval. Out of scope are splitting or combining payments, fees, exchange rates, streaming updates and probabilistic predictions.
