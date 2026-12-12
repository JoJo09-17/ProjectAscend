"""Isolated, opt-in ProjectAscend FluidNinja query A/B captures.
No production map is edited. Native baseline and optimized use the same DLL.
"""
import argparse, hashlib, json, subprocess, time
from pathlib import Path
ROOT = Path(__file__).resolve().parents[1]
EXE = ROOT.parent / "UnrealEngine/Engine/Binaries/Win64/UnrealEditor-Cmd.exe"
p = argparse.ArgumentParser()
p.add_argument("--run", default="QueryOptimization-20260921")
p.add_argument("--repeats", type=int, default=3)
p.add_argument("--samples", type=int, default=900)
p.add_argument("--warmup", type=int, default=300)
p.add_argument("--pilot", action="store_true")
a = p.parse_args()
out = ROOT / "Saved/Performance" / a.run
out.mkdir(parents=True, exist_ok=True)
# check_output regards PowerShell's missing-process exit status as a failure.
def check_idle():
    probe = subprocess.run(["powershell", "-NoProfile", "-Command",
        "Get-CimInstance Win32_Process | Where-Object { $_.Name -in @('UnrealEditor.exe','UnrealEditor-Cmd.exe','UnrealInsights.exe','cl.exe') -or ($_.Name -eq 'dotnet.exe' -and $_.CommandLine -like '*UnrealBuildTool.dll*') } | Select-Object -ExpandProperty ProcessId"], capture_output=True, text=True)
    assert not probe.stdout.strip(), "Close editors/analysis/build processes before measuring: " + probe.stdout.strip()
check_idle()
dll = ROOT / "Plugins/FluidNinjaCpp/Binaries/Win64/UnrealEditor-FluidNinjaCpp.dll"
manifest = dict(started=time.strftime("%Y-%m-%dT%H:%M:%S"), snapshot_commit="f5920fc",
    head=subprocess.check_output(["git","rev-parse","HEAD"], cwd=ROOT, text=True).strip(),
    dll_sha256=hashlib.sha256(dll.read_bytes()).hexdigest(), warmup=a.warmup, samples=a.samples,
    repeats=a.repeats, fixed_dt=1/60, viewport="1280x720", configuration="Editor Development -game -RenderOffscreen D3D12",
    scope="Isolated migrated examples and synthetic 32-point/1000-filler-actor query stress, NOT production gameplay or bone-gather benchmark",
    fidelity="No resolution, solver iteration, sampling, material or frame-latency changes between native query modes")
(out/"manifest.json").write_text(json.dumps(manifest, indent=2), encoding="utf-8")
conditions = [
    ("Example2","NinjaLive2",0,0,0,True),
    ("Example4","NinjaLive4",0,0,0,True),
    ("World32","NinjaLive2",32,1000,0,True),
    ("Surface32","NinjaLive2",32,1000,1,True),
    ("World32Control","NinjaLive2",32,1000,0,False),
    ("Surface32Control","NinjaLive2",32,1000,1,False),
]
if a.pilot: conditions = conditions[:1]
jobs=[]
for rep in range(1,a.repeats+1):
    for name,case,points,fillers,surface,trace in (conditions if rep%2 else list(reversed(conditions))):
        for mode in ([0,1] if rep%2 else [1,0]):
            jobs.append(dict(id=f"{name}-M{mode}-R{rep}",case=case,version="Native",mode=mode,
                points=points,fillers=fillers,surface=surface,trace=trace,repeat=rep,condition=name))
    if not a.pilot:
        jobs.append(dict(id=f"BP2-R{rep}",case="NinjaLive2",version="Reference",mode=1,
            points=0,fillers=0,surface=0,trace=True,repeat=rep,condition="BP2"))
(out/"jobs.json").write_text(json.dumps(jobs,indent=2),encoding="utf-8")
for index,j in enumerate(jobs,1):
    check_idle()
    assert hashlib.sha256(dll.read_bytes()).hexdigest()==manifest['dll_sha256'], "DLL changed during capture suite"
    folder=out/j["id"]
    if (folder/"complete.txt").exists() and (folder/"frames.csv").exists():
        print(f'{index}/{len(jobs)} cached {j["id"]}',flush=True); continue
    assert not folder.exists(), f"Incomplete capture exists: {folder}; inspect, do not silently overwrite"
    folder.mkdir()
    command=[str(EXE),str(ROOT/"ProjectAscend.uproject"),
        f'/Game/FluidNinjaLive/Cpp/Performance/Perf_{j["case"]}_{j["version"]}?game=/Script/Engine.GameModeBase',
        "-game","-RenderOffscreen","-windowed","-ResX=1280","-ResY=720","-ForceRes","-NinjaPerf",
        "-NinjaPerfSolver=2","-NinjaPerfMaterial=Authored",
        f"-NinjaPerfWarmup={a.warmup}",f"-NinjaPerfSamples={a.samples}",f"-NinjaPerfDir={folder.as_posix()}",
        f'-NinjaQueryMode={j["mode"]}',f'-NinjaExtraPoints={j["points"]}',
        f'-NinjaFillerActors={j["fillers"]}',f'-NinjaSurfaceOnly={j["surface"]}',
        "-unattended","-nop4","-nosplash","-nosound","-d3d12",f'-abslog={(folder/"runtime.log").as_posix()}']
    # These are unattended benchmark processes, not interactive editor targets.
    # Prevent another task's SaveAndCloseEditor.py from discovering/closing them.
    command += ['-ini:Engine:[/Script/PythonScriptPlugin.PythonScriptPluginSettings]:bRemoteExecution=False']
    command += (["-trace=cpu,gpu,frame,bookmark,counters,region",f'-tracefile={(folder/"capture.utrace").as_posix()}']
                if j["trace"] else ["-trace=bookmark"])
    (folder/"command.json").write_text(json.dumps(command,indent=2),encoding="utf-8")
    start=time.monotonic()
    with (folder/"process.log").open("w",encoding="utf-8") as log:
        proc=subprocess.Popen(command,cwd=ROOT,stdout=log,stderr=subprocess.STDOUT,
                              creationflags=subprocess.CREATE_NO_WINDOW)
        try: rc=proc.wait(timeout=300)
        except subprocess.TimeoutExpired:
            # This is our unattended, unsaved benchmark process, never the user's editor.
            proc.terminate(); proc.wait(timeout=30)
            raise RuntimeError(f'Benchmark timeout: {j["id"]}')
    assert rc==0 and (folder/"complete.txt").exists() and (folder/"frames.csv").exists(), f'Capture failed {j["id"]}, exit={rc}'
    print(f'{index}/{len(jobs)} complete {j["id"]} {time.monotonic()-start:.1f}s',flush=True)
manifest["completed"]=time.strftime("%Y-%m-%dT%H:%M:%S")
assert hashlib.sha256(dll.read_bytes()).hexdigest()==manifest['dll_sha256'], "DLL changed during capture suite"
(out/"manifest.json").write_text(json.dumps(manifest,indent=2),encoding="utf-8")
