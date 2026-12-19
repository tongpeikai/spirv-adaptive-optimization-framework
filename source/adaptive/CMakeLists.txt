# Copyright (c) 2026 SPIRV Adaptive Optimization Framework contributors.
#
# Licensed under the Apache License, Version 2.0 (the "License");
# you may not use this file except in compliance with the License.
# You may obtain a copy of the License at
#
#     http://www.apache.org/licenses/LICENSE-2.0
#
# Unless required by applicable law or agreed to in writing, software
# distributed under the License is distributed on an "AS IS" BASIS,
# WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
# See the License for the specific language governing permissions and
# limitations under the License.

set(SPIRV_ADAPTIVE_SOURCES adaptive_optimizer.cpp adaptive_optimizer.h)
add_library(SPIRV-Tools-adaptive STATIC ${SPIRV_ADAPTIVE_SOURCES})
spvtools_default_compile_options(SPIRV-Tools-adaptive)
target_include_directories(SPIRV-Tools-adaptive PUBLIC ${spirv-tools_SOURCE_DIR}/include ${spirv-tools_SOURCE_DIR})
target_link_libraries(SPIRV-Tools-adaptive PUBLIC SPIRV-Tools-opt ${SPIRV_TOOLS_FULL_VISIBILITY})
