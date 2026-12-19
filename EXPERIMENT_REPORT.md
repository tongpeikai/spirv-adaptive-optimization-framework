# Lightweight experiment report

The benchmark is intentionally reproducible and does not contain invented
numbers. Run `python3 experiments/run_adaptive_benchmark.py` after building
`spirv-adaptive-opt`; it writes raw JSON/CSV under `experiments/results/`.

The report compares the same small SPIR-V binary with native `spirv-opt -O`,
native `-Os`, and the adaptive executable. It records input/output words,
bytes, wall time, validation status, fallback status, and cache observations.

The checked-in run used 10 existing small SPIR-V corpus modules with the same
Release build. Raw records are in `experiments/results/benchmark.json` and
`benchmark.csv`; the measured summary is:

| Metric | Result |
|---|---:|
| Cases | 10 |
| Adaptive wall-time P50 | 52.75 ms |
| Adaptive wall-time P95 | 146.98 ms |
| Repeat cache hit rate | 100% (10/10) |
| Valid adaptive/native result rate | 100% (10/10) |
| Mean adaptive input-size delta | -10.14% |

The adaptive output matched the native `-O` and `-Os` byte size for all ten
cases. This is a small engineering sample, not a claim of GPU runtime speedup;
the result also demonstrates that the upstream recipe remains the dominant
optimization implementation.

Cache comparison on `graphicsfuzz_000.spv`, two repetitions in one process,
was also recorded in `experiments/results/cache_comparison.json`: cache-on
reported 1 hit, 5,548 bytes resident, and 114.56 ms wall time; cache-off
reported 0 hits, 0 resident bytes, and 203.41 ms. This single small run shows
cache correctness and a favorable timing sample, but it is too small for a
performance claim; repeated process/timing noise dominates the workload, so no
general acceleration claim is made.

The final CTest registration contains three tests: `spirv-adaptive-selftest`,
`spirv-adaptive-e2e`, and `spirv-adaptive-failure-replay`; all three passed.
The first test contains assertions for feature extraction, cache hits, LRU
eviction, oversize bypass, injected fallback, and invalid-input rejection.

Failure localization was exercised separately with `--inject-failure-at 2` on
`graphicsfuzz_000.spv`: the JSON report identified `merge-return` at prefix 2,
returned the last validated 7,968-byte checkpoint, and marked `fallback=true`.
The self-test also covers invalid input rejection, LRU eviction, oversize cache
bypass, and repeated-key cache hits.
Negative results are retained. A compiler-equipped CI runner is required for
the numerical section because this source snapshot has no compiler installed.

Known limitations: the public Optimizer API exposes recipes rather than
individual pass callbacks, so attribution is recipe-level; CFG edge and loop
counts are conservative structural indicators, not a replacement for
SPIRV-Tools' internal CFG analyses; semantic equivalence is not claimed.
