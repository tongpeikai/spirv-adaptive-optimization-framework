// Copyright (c) 2026 SPIRV Adaptive Optimization Framework contributors.
// Licensed under the Apache License, Version 2.0.
#include "source/adaptive/adaptive_optimizer.h"
#include <cassert>
#include <iostream>

int main() {
  const char* text = "OpCapability Shader\nOpMemoryModel Logical GLSL450\nOpEntryPoint Vertex %1 \"main\"\n%void = OpTypeVoid\n%fn = OpTypeFunction %void\n%1 = OpFunction %void None %fn\n%2 = OpLabel\nOpReturn\nOpFunctionEnd\n";
  spvtools::SpirvTools tools(SPV_ENV_VULKAN_1_1); std::vector<uint32_t> input;
  assert(tools.Assemble(text, &input));
  auto f = spvtools::adaptive::Analyze(input); assert(f.functions == 1 && f.blocks == 1);
  spvtools::adaptive::ResultCache cache(16 * 1024);
  spvtools::adaptive::Options options; options.max_passes = 1;
  auto first = spvtools::adaptive::Optimize(input, options, &cache);
  assert(first.success && !first.cache_hit);
  auto second = spvtools::adaptive::Optimize(input, options, &cache);
  assert(second.success && second.cache_hit && cache.hits() == 1);
  spvtools::adaptive::ResultCache bounded(16);
  bounded.Put("a", std::vector<uint32_t>(4, 1));
  bounded.Put("b", std::vector<uint32_t>(4, 2));
  assert(bounded.evictions() == 1 && bounded.bytes() == 16);
  bounded.Put("oversize", std::vector<uint32_t>(5, 3));
  assert(bounded.evictions() == 1);
  options.inject_failure_at = 0;
  auto injected = spvtools::adaptive::Optimize(input, options);
  assert(injected.success && injected.fell_back && injected.diagnostics.find("prefix 0") != std::string::npos);
  std::vector<uint32_t> bad(5, 0); auto rejected = spvtools::adaptive::Optimize(bad, options);
  assert(!rejected.success); std::cout << "adaptive selftest passed\n";
}
