# SPIRV Adaptive Optimization Framework

The framework is an intentionally small adapter around SPIRV-Tools' public
assembler, validator and optimizer APIs.

`source/adaptive/adaptive_optimizer.{h,cpp}` contains the seven capabilities:
the word-level structural analyzer, feature-driven mode selection, guarded
optimization controller, pass attribution records, bounded LRU result cache,
integrity guard/fallback, and JSON replay diagnostics. `tools/adaptive-opt`
provides the executable path `SPIR-V assembly/binary -> analysis -> native
Optimizer -> Validator -> binary`.

The analyzer consumes real module instructions and records opcode, function,
block, branch, memory, constant and Phi features. It deliberately does not
reimplement SPIRV-Tools CFG or SSA. The optimizer remains responsible for
legal pass ordering; adaptive policy chooses the upstream performance or size
recipe and the guard validates the resulting checkpoint.

The cache is bounded and deterministic but intentionally scoped to one
optimizer invocation/object (the CLI uses it for `--repeat`); it is not a
process-global concurrent cache.

The time limit is a soft policy and is checked only at safe pass boundaries;
it is not a hard real-time guarantee. The maintained upstream recipe is first
queried for its ordered pass names, then replayed one pass at a time through
the public Optimizer API. Each prefix is validated and recorded, so pass
budgets, instruction/structure deltas, failure prefix, and safe fallback are
observable without reimplementing the pass manager. `--inject-failure-at N`
provides a deterministic test-only failure point; it is reported separately
from genuine input validation failures and never represents an upstream bug.
