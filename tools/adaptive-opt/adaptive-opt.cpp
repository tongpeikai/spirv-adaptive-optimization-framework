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
#include <fstream>
#include <iostream>

static bool Read(const std::string& p, std::vector<uint32_t>* b) {
  std::ifstream f(p, std::ios::binary); if(!f) return false; f.seekg(0,std::ios::end); auto n=f.tellg(); f.seekg(0);
  if(p.size()>7 && p.substr(p.size()-7)==".spvasm") { std::string s((std::istreambuf_iterator<char>(f)),{}); spvtools::SpirvTools c(SPV_ENV_VULKAN_1_1); return c.Assemble(s,b); }
  b->resize(static_cast<size_t>(n)/4); f.read(reinterpret_cast<char*>(b->data()),n); return !b->empty();
}
int main(int argc,char** argv){if(argc<3){std::cerr<<"usage: spirv-adaptive-opt input.spv[.spvasm] output.spv [--size|--fast] [--no-guard] [--no-cache] [--max-passes N] [--max-ms N] [--max-growth N] [--inject-failure-at N] [--repeat N] [--report file]\n";return 2;}std::vector<uint32_t> in; if(!Read(argv[1],&in)){std::cerr<<"read/assemble failed\n";return 2;}spvtools::adaptive::Options o;std::string report;int repeat=1;for(int i=3;i<argc;++i){std::string a=argv[i];if(a=="--size")o.mode=spvtools::adaptive::Options::kSize;else if(a=="--fast")o.mode=spvtools::adaptive::Options::kFast;else if(a=="--no-guard")o.guard=false;else if(a=="--no-cache")o.cache=false;else if(a=="--report"&&i+1<argc)report=argv[++i];else if(a=="--max-passes"&&i+1<argc)o.max_passes=std::stoull(argv[++i]);else if(a=="--max-ms"&&i+1<argc)o.max_ms=std::stoull(argv[++i]);else if(a=="--max-growth"&&i+1<argc)o.max_growth_percent=std::stoull(argv[++i]);else if(a=="--inject-failure-at"&&i+1<argc)o.inject_failure_at=std::stoull(argv[++i]);else if(a=="--repeat"&&i+1<argc)repeat=std::stoi(argv[++i]);}spvtools::adaptive::ResultCache cache;spvtools::adaptive::Result r;for(int i=0;i<repeat;++i){r=spvtools::adaptive::Optimize(in,o,o.cache?&cache:nullptr);if(!r.success){std::cerr<<r.diagnostics<<"\n";return 1;}}std::ofstream out(argv[2],std::ios::binary);out.write(reinterpret_cast<const char*>(r.binary.data()),r.binary.size()*4);std::string j=r.ToJson();if(report.empty())std::cout<<j<<"\n";else {std::ofstream rf(report);rf<<j<<"\n";}return 0;}
