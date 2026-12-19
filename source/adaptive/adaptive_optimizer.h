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
#ifndef SPIRV_TOOLS_ADAPTIVE_OPTIMIZER_H_
#define SPIRV_TOOLS_ADAPTIVE_OPTIMIZER_H_

#include <cstdint>
#include <string>
#include <vector>
#include <unordered_map>
#include <list>

#include "spirv-tools/libspirv.hpp"
#include "spirv-tools/optimizer.hpp"

namespace spvtools { namespace adaptive {

struct Features {
  uint64_t instructions = 0, functions = 0, blocks = 0, cfg_edges = 0;
  uint64_t loads = 0, stores = 0, branches = 0, constants = 0, phis = 0;
  uint64_t loops = 0;
  std::unordered_map<uint32_t, uint64_t> opcode_counts;
  std::string ToJson() const;
};

Features Analyze(const std::vector<uint32_t>& binary);

struct Options {
  enum Mode { kPerformance, kSize, kFast } mode = kPerformance;
  uint64_t max_passes = 64, max_ms = 0, max_growth_percent = 50;
  uint64_t inject_failure_at = UINT64_MAX;
  bool guard = true, cache = true;
  std::string target = "vulkan1.1";
};

struct PassRecord { std::string name, status, reason; uint64_t before=0, after=0, elapsed_us=0, before_bytes=0, after_bytes=0; };
struct Result { bool success=false, cache_hit=false, fell_back=false; size_t cache_hits=0, cache_misses=0, cache_evictions=0, cache_bytes=0; std::vector<uint32_t> binary; Features before, after; std::vector<PassRecord> passes; std::string diagnostics; std::string ToJson() const; };

class ResultCache {
 public:
  explicit ResultCache(size_t limit = 16u * 1024u * 1024u) : limit_(limit) {}
  bool Get(const std::string& key, std::vector<uint32_t>* value);
  void Put(const std::string& key, const std::vector<uint32_t>& value);
  size_t hits() const { return hits_; } size_t misses() const { return misses_; }
  size_t evictions() const { return evictions_; } size_t bytes() const { return bytes_; }
 private:
  struct Entry { std::string key; std::vector<uint32_t> value; };
  size_t limit_, bytes_=0, hits_=0, misses_=0, evictions_=0;
  std::list<Entry> lru_; std::unordered_map<std::string, std::list<Entry>::iterator> map_;
};

Result Optimize(const std::vector<uint32_t>& input, const Options& options, ResultCache* cache = nullptr);

}}  // namespace spvtools::adaptive
#endif
