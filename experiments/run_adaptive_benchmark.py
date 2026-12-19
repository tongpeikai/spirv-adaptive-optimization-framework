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

import csv, json, pathlib, subprocess, sys, time

root = pathlib.Path(__file__).resolve().parents[1]
tool_name = "spirv-adaptive-opt.exe" if sys.platform == "win32" else "spirv-adaptive-opt"
opt_name = "spirv-opt.exe" if sys.platform == "win32" else "spirv-opt"
tool_candidates = [root / "build-adaptive-vs" / "tools" / "Release", root / "build-adaptive" / "tools"]
tool_dir = next((p for p in tool_candidates if (p / tool_name).exists()), tool_candidates[0])
exe = tool_dir / tool_name
sample_inputs = [root / "test" / "fuzzers" / "corpora" / "spv" / (f"graphicsfuzz_{i:03d}.spv") for i in range(10)]
sample_inputs = [p for p in sample_inputs if p.exists()]
spirv_opt = tool_dir / opt_name
outdir = root / "experiments" / "results"; outdir.mkdir(parents=True, exist_ok=True)
rows=[]
for index, sample in enumerate(sample_inputs):
    stem=f"case_{index:02d}"; out=outdir/(stem+".spv"); report=outdir/(stem+".json"); t=time.perf_counter()
    p=subprocess.run([str(exe),str(sample),str(out),"--report",str(report),"--repeat","2"],capture_output=True,text=True)
    elapsed_ms=(time.perf_counter()-t)*1000
    data=json.loads(report.read_text()) if report.exists() else {"success":False,"diagnostics":p.stderr}
    base=[]
    for flag in ["-O", "-Os"]:
        bout=outdir/(stem+flag[1:]+".spv"); bt=time.perf_counter(); bp=subprocess.run([str(spirv_opt),flag,str(sample),"-o",str(bout)],capture_output=True,text=True); bms=(time.perf_counter()-bt)*1000
        base.append((flag,bms,bout.stat().st_size if bout.exists() else 0,bp.returncode==0))
    rows.append({"case":sample.name,"adaptive_ms":elapsed_ms,"success":data.get("success",False),"input_bytes":sample.stat().st_size,"adaptive_bytes":out.stat().st_size if out.exists() else 0,"native_O_bytes":base[0][2],"native_Os_bytes":base[1][2],"cache_hit_on_repeat":data.get("cache_hit",False),"cache_hits":data.get("cache",{}).get("hits",0),"fallback":data.get("fallback",False),"native_valid":base[0][3] and base[1][3]})
(outdir/"benchmark.json").write_text(json.dumps(rows,indent=2))
times=sorted(r["adaptive_ms"] for r in rows)
def percentile(values, p):
    if not values: return 0
    k=(len(values)-1)*p; lo=int(k); hi=min(lo+1,len(values)-1)
    return values[lo]+(values[hi]-values[lo])*(k-lo)
summary={"cases":len(rows),"p50_ms":percentile(times,.50),"p95_ms":percentile(times,.95),"cache_hit_rate":sum(r["cache_hit_on_repeat"] for r in rows)/len(rows),"valid_rate":sum(r["success"] and r["native_valid"] for r in rows)/len(rows),"adaptive_size_delta_mean":sum((r["adaptive_bytes"]-r["input_bytes"])/r["input_bytes"] for r in rows)/len(rows)}
(outdir/"summary.json").write_text(json.dumps(summary,indent=2))
if sample_inputs:
    comparison=[]
    for label, extra in [("cache_on", []), ("cache_off", ["--no-cache"])]:
        out=outdir/("cache-"+label+".spv"); report=outdir/("cache-"+label+".json"); t=time.perf_counter()
        subprocess.run([str(exe),str(sample_inputs[0]),str(out),"--report",str(report),"--repeat","2",*extra],capture_output=True,text=True)
        data=json.loads(report.read_text()); comparison.append({"condition":label,"elapsed_ms":(time.perf_counter()-t)*1000,"cache_hit":data.get("cache_hit",False),"cache_hits":data.get("cache",{}).get("hits",0),"cache_bytes":data.get("cache",{}).get("bytes",0),"output_bytes":out.stat().st_size})
    (outdir/"cache_comparison.json").write_text(json.dumps(comparison,indent=2))
(outdir/"summary.json").write_text(json.dumps(summary,indent=2))
with (outdir/"benchmark.csv").open("w",newline="") as f:
    w=csv.DictWriter(f,fieldnames=rows[0].keys()); w.writeheader(); w.writerows(rows)
print(json.dumps(rows,indent=2))
