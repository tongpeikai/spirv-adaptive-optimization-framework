# SPIRV Adaptive Optimization Framework

This is a lightweight C++ extension of SPIRV-Tools for compiler-toolchain
engineering. It adds `spirv-adaptive-opt` without changing upstream `spirv-opt`.

Build:

```sh
cmake -S . -B build-adaptive -G Ninja -DCMAKE_BUILD_TYPE=Release -DSPIRV_SKIP_TESTS=ON
cmake --build build-adaptive --target spirv-adaptive-opt -j2
```

Run on assembly or binary input:

```sh
build-adaptive/spirv-adaptive-opt experiments/sample.spvasm out.spv --report report.json
```

Use `--no-cache` for a same-process cache-off comparison. `--inject-failure-at N`
is a deterministic failure-localization test hook; it is not an upstream bug.

The focused CTest suite has three cases: library self-test, end-to-end
optimization, and deterministic failure replay.

See [ARCHITECTURE.md](ARCHITECTURE.md) and [EXPERIMENT_REPORT.md](EXPERIMENT_REPORT.md).
