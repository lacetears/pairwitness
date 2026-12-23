# Release notes

## 0.1.0-rc.2

Added `--check` for read-only import triage. It reports row counts, eligible pairs and rows with no candidate on each side. Diagnostics identify the input side and malformed line without printing its contents.

## 0.1.0-rc.1 · December 15, 2026

Initial candidate for local evaluation. Includes the C++20 library, CSV interface, all-optimum edge labels and a full alternate assignment for one disputed pair. Supports up to 32 workers across independent groups. The empty, unmatched and conflicting-reference cases are included in the examples or test corpus.

The pre-release implementation rejected many small independent groups at the single-network size limit. The component scheduler corrects that behavior. Dense connected jobs remain bounded. Review the [input contract](docs/design.md) and [measured costs](docs/benchmarks.md) before integrating.
