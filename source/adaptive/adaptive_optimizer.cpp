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
#include "adaptive_optimizer.h"
#include "spirv/unified1/spirv.hpp"
#include <algorithm>
#include <chrono>
#include <sstream>

namespace spvtools { namespace adaptive {
namespace { uint32_t Op(uint32_t w) { return w & 0xffffu; } uint32_t Wc(uint32_t w) { return w >> 16; }
std::string Q(const std::string& s) { std::string r="\""; for(char c:s) r += c=='"' ? "\\\"" : std::string(1,c); return r+"\""; }
}
Features Analyze(const std::vector<uint32_t>& b) {
  Features f; std::vector<uint32_t> labels;
  for(size_t i=5;i<b.size();) { uint32_t wc=Wc(b[i]); if(!wc || i+wc>b.size()) break; uint32_t op=Op(b[i]); ++f.instructions; ++f.opcode_counts[op];
    if(op==spv::OpFunction) ++f.functions;
    if(op==spv::OpLabel) { ++f.blocks; labels.push_back(b[i+1]); }
    if(op==spv::OpLoad) ++f.loads;
    if(op==spv::OpStore) ++f.stores;
    if(op==spv::OpBranch || op==spv::OpBranchConditional || op==spv::OpSwitch) ++f.branches;
    if(op==spv::OpConstant || op==spv::OpConstantTrue || op==spv::OpConstantFalse || op==spv::OpConstantNull || op==spv::OpSpecConstant || op==spv::OpSpecConstantTrue || op==spv::OpSpecConstantFalse || op==spv::OpSpecConstantComposite || op==spv::OpSpecConstantOp) ++f.constants;
    if(op==spv::OpPhi) ++f.phis;
    i+=wc;
  }
  f.cfg_edges = f.blocks ? f.blocks-1 + f.branches : 0; f.loops = f.cfg_edges > f.blocks ? f.cfg_edges-f.blocks+1 : 0; return f;
}
std::string Features::ToJson() const { std::ostringstream s; s<<"{\"instructions\":"<<instructions<<",\"functions\":"<<functions<<",\"blocks\":"<<blocks<<",\"cfg_edges\":"<<cfg_edges<<",\"loads\":"<<loads<<",\"stores\":"<<stores<<",\"branches\":"<<branches<<",\"constants\":"<<constants<<",\"phis\":"<<phis<<",\"loops\":"<<loops<<"}"; return s.str(); }
bool ResultCache::Get(const std::string& k,std::vector<uint32_t>* v){auto i=map_.find(k);if(i==map_.end()){++misses_;return false;} lru_.splice(lru_.begin(),lru_,i->second);*v=i->second->value;++hits_;return true;}
void ResultCache::Put(const std::string& k,const std::vector<uint32_t>& v){size_t n=v.size()*4;if(n>limit_)return;auto i=map_.find(k);if(i!=map_.end()){bytes_-=i->second->value.size()*4;lru_.erase(i->second);map_.erase(i);}while(bytes_+n>limit_&&!lru_.empty()){auto x=--lru_.end();bytes_-=x->value.size()*4;map_.erase(x->key);lru_.pop_back();++evictions_;}lru_.push_front({k,v});map_[k]=lru_.begin();bytes_+=n;}
namespace {
std::string InterfaceFingerprint(const std::vector<uint32_t>& b) {
  std::ostringstream out;
  for (size_t i = 5; i < b.size();) {
    const uint32_t wc = Wc(b[i]); if (!wc || i + wc > b.size()) break;
    const uint32_t op = Op(b[i]);
    // Entry-point declarations and resource/interface decorations are the
    // protected ABI surface.  This is a constraint check, not equivalence.
    if (op == spv::OpEntryPoint || op == spv::OpDecorate) {
      for (uint32_t j = 0; j < wc; ++j) out << b[i + j] << ',';
      out << ';';
    }
    i += wc;
  }
  return out.str();
}
}

Result Optimize(const std::vector<uint32_t>& input, const Options& o,
                ResultCache* c) {
  Result r; r.before = Analyze(input);
  const std::string key = std::string(reinterpret_cast<const char*>(input.data()),
                                      input.size() * 4) + ":" + o.target + ":" +
                          std::to_string(o.mode) + ":" +
                          std::to_string(o.max_passes) + ":" +
                          std::to_string(o.max_growth_percent) + ":" +
                          std::to_string(o.inject_failure_at);
  auto copy_cache_stats = [&]() { if (c) { r.cache_hits = c->hits(); r.cache_misses = c->misses(); r.cache_evictions = c->evictions(); r.cache_bytes = c->bytes(); } };
  if (c && o.cache && c->Get(key, &r.binary)) {
    r.success = true; r.cache_hit = true; r.after = Analyze(r.binary);
    r.passes.push_back({"cache", "hit", "complete-key-match", r.before.instructions,
                        r.after.instructions, 0}); copy_cache_stats(); return r;
  }
  SpirvTools tools(SPV_ENV_VULKAN_1_1);
  if (o.guard && !tools.Validate(input)) {
    r.diagnostics = "input validation failed; no valid checkpoint"; copy_cache_stats(); return r;
  }

  // Ask upstream for its maintained recipe, then replay it one pass at a time.
  // The order is unchanged; every prefix is a safe deterministic checkpoint.
  // Feature policy: tiny arithmetic-only modules benefit from a short CCP
  // recipe; memory/branch/loop-heavy modules retain upstream -O ordering.
  const Options::Mode effective_mode =
      (o.mode == Options::kPerformance && r.before.instructions < 32 &&
       r.before.loads == 0 && r.before.stores == 0 && r.before.loops == 0)
          ? Options::kFast : o.mode;
  Optimizer recipe(SPV_ENV_VULKAN_1_1);
  if (effective_mode == Options::kSize) recipe.RegisterSizePasses(true);
  else if (effective_mode == Options::kFast) recipe.RegisterPassFromFlag("--ccp");
  else recipe.RegisterPerformancePasses(true);
  std::vector<std::string> names;
  for (const char* name : recipe.GetPassNames()) names.emplace_back(name);
  if (o.max_passes && names.size() > o.max_passes)
    names.resize(static_cast<size_t>(o.max_passes));
  std::vector<uint32_t> current = input;
  const std::string protected_interface = InterfaceFingerprint(input);
  const auto pipeline_start = std::chrono::steady_clock::now();
  for (size_t index = 0; index < names.size(); ++index) {
    if (index == o.inject_failure_at) {
      r.passes.push_back({names[index], "failed", "injected; replay-prefix=" + std::to_string(index),
                          Analyze(current).instructions, Analyze(current).instructions, 0,
                          current.size() * 4, current.size() * 4});
      r.fell_back = true; r.binary = current; r.after = Analyze(current);
      r.success = true; r.diagnostics = "injected failure localized at prefix " + std::to_string(index);
      copy_cache_stats(); return r;
    }
    const auto start = std::chrono::steady_clock::now();
    Optimizer one(SPV_ENV_VULKAN_1_1);
    const std::string flag = names[index].rfind("--", 0) == 0 ? names[index] : "--" + names[index];
    if (!one.RegisterPassFromFlag(flag, true)) {
      r.passes.push_back({names[index], "failed", "registration", Analyze(current).instructions,
                          Analyze(current).instructions, 0, current.size() * 4, current.size() * 4});
      r.diagnostics = "pipeline replay failed at prefix " + std::to_string(index);
      r.binary = current; r.after = Analyze(current); r.success = true; copy_cache_stats(); return r;
    }
    std::vector<uint32_t> next;
    if (!one.Run(current.data(), current.size(), &next)) {
      r.passes.push_back({names[index], "failed", "execution; replay-prefix=" + std::to_string(index),
                          Analyze(current).instructions, Analyze(current).instructions, 0,
                          current.size() * 4, current.size() * 4});
      r.diagnostics = "pipeline execution failed at prefix " + std::to_string(index);
      r.binary = current; r.after = Analyze(current); r.success = true; copy_cache_stats(); return r;
    }
    const uint64_t elapsed = static_cast<uint64_t>(std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now() - start).count());
    const Features before = Analyze(current), after = Analyze(next);
    if (o.guard && (!tools.Validate(next) || InterfaceFingerprint(next) != protected_interface ||
        (before.instructions && after.instructions > before.instructions * (100 + o.max_growth_percent) / 100))) {
      r.passes.push_back({names[index], "fallback", "integrity-check; replay-prefix=" + std::to_string(index), before.instructions, before.instructions, elapsed, current.size() * 4, current.size() * 4});
      r.fell_back = true; r.binary = current; r.after = before;
      r.diagnostics = "integrity guard fallback at prefix " + std::to_string(index); copy_cache_stats(); return r;
    }
    r.passes.push_back({names[index], "executed", after.instructions == before.instructions ? "low-benefit:no-change" : "changed", before.instructions, after.instructions, elapsed, current.size() * 4, next.size() * 4});
    current.swap(next);
    const uint64_t total_ms = static_cast<uint64_t>(std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - pipeline_start).count());
    if (o.max_ms && total_ms >= o.max_ms) { r.diagnostics = "soft time budget reached at prefix " + std::to_string(index + 1); break; }
  }
  r.binary = current; r.after = Analyze(current); r.success = true;
  if (c && o.cache) c->Put(key, current);
  copy_cache_stats();
  return r;
}
std::string Result::ToJson() const {std::ostringstream s;s<<"{\"success\":"<<(success?"true":"false")<<",\"cache_hit\":"<<(cache_hit?"true":"false")<<",\"fallback\":"<<(fell_back?"true":"false")<<",\"cache\":{\"hits\":"<<cache_hits<<",\"misses\":"<<cache_misses<<",\"evictions\":"<<cache_evictions<<",\"bytes\":"<<cache_bytes<<"},\"before\":"<<before.ToJson()<<",\"after\":"<<after.ToJson()<<",\"passes\":[";for(size_t i=0;i<passes.size();++i){if(i)s<<",";s<<"{\"name\":"<<Q(passes[i].name)<<",\"status\":"<<Q(passes[i].status)<<",\"reason\":"<<Q(passes[i].reason)<<",\"before\":"<<passes[i].before<<",\"after\":"<<passes[i].after<<",\"before_bytes\":"<<passes[i].before_bytes<<",\"after_bytes\":"<<passes[i].after_bytes<<",\"elapsed_us\":"<<passes[i].elapsed_us<<"}";}s<<"],\"diagnostics\":"<<Q(diagnostics)<<"}";return s.str();}
}}
