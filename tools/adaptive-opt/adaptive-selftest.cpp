// Copyright (c) 2026 SPIRV Adaptive Optimization Framework contributors.
//
// Licensed under the Apache License, Version 2.0 (the "License");
// you may not use this file except in compliance with the License.
// You may obtain a copy of the License at
//
//     http://www.apache.org/licenses/LICENSE-2.0
//
// Unless required by applicable law or agreed to in writing, software
// distributed under the License is distributed on an "AS IS" BASIS,
// WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
// See the License for the specific language governing permissions and
// limitations under the License.
#include "source/adaptive/adaptive_optimizer.h"
#include <cstdlib>
#include <iostream>

namespace {
void Require(bool condition, const char* message) {
  if (!condition) { std::cerr << "adaptive selftest failed: " << message << "\n"; std::exit(1); }
}
}

int main() {
  const char* text = "OpCapability Shader\nOpMemoryModel Logical GLSL450\nOpEntryPoint Vertex %1 \"main\"\n%void = OpTypeVoid\n%fn = OpTypeFunction %void\n%1 = OpFunction %void None %fn\n%2 = OpLabel\nOpReturn\nOpFunctionEnd\n";
  spvtools::SpirvTools tools(SPV_ENV_VULKAN_1_1); std::vector<uint32_t> input;
  Require(tools.Assemble(text, &input), "assembly");
  auto f = spvtools::adaptive::Analyze(input);
  Require(f.functions == 1 && f.blocks == 1, "feature analysis");
  spvtools::adaptive::ResultCache cache(16 * 1024);
  spvtools::adaptive::Options options; options.max_passes = 1;
  auto first = spvtools::adaptive::Optimize(input, options, &cache);
  Require(first.success && !first.cache_hit, "first optimization");
  auto second = spvtools::adaptive::Optimize(input, options, &cache);
  Require(second.success && second.cache_hit && cache.hits() == 1, "cache hit");
  spvtools::adaptive::ResultCache bounded(16);
  bounded.Put("a", std::vector<uint32_t>(4, 1));
  bounded.Put("b", std::vector<uint32_t>(4, 2));
  Require(bounded.evictions() == 1 && bounded.bytes() == 16, "LRU eviction");
  bounded.Put("oversize", std::vector<uint32_t>(5, 3));
  Require(bounded.evictions() == 1, "oversize bypass");
  options.inject_failure_at = 0;
  auto injected = spvtools::adaptive::Optimize(input, options);
  Require(injected.success && injected.fell_back && injected.diagnostics.find("prefix 0") != std::string::npos, "failure replay");
  std::vector<uint32_t> bad(5, 0); auto rejected = spvtools::adaptive::Optimize(bad, options);
  Require(!rejected.success, "invalid input rejection"); std::cout << "adaptive selftest passed\n";
}
