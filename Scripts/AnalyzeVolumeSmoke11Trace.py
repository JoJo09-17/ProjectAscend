"""Export the per-stage timings from TraceVolumeSmoke11 using Unreal Insights."""
import argparse
import csv
import re
import statistics
import subprocess
from collections import defaultdict
from pathlib import Path

from BenchmarkVolumeSmoke11 import EDITOR


def export(trace):
    folder = trace.parent / "Events" / trace.stem
    folder.mkdir(parents=True, exist_ok=True)
    # The Insights export resolves parameterized GPU timer names to their base names.
    # Preserve the event hierarchy and check the concrete material names in the matching ProfileGPU log.
    columns = "-columns=ThreadName,TimerName,StartTime,EndTime,Depth"
    cpu_timers = ",".join((
        "Smoke11*", "VolumeSmokeContainer11", "AscendBakedVolumeSmoke", "ReceiveBeginPlay",
        "UserConstructionScript", "ExecuteUbergraph_BP_VolumeSmokeContainer", "RefreshLighting",
        "DrawMaterialToRenderTarget", "DispatchCanvasRenderCommands", "CanvasDrawTiles",
        "MaterialDrawEvent", "RenderTranslucency", "RHI_Translate", "CollectGarbageInternal",
        "*_LoadSerialize", "*_PostLoad", "UpdateDeferredResource", "*Buffer::InitRHI",
        "FShaderCompilingManager::FinishCompilation", "FShaderCompilingManager::BlockOnShaderMapCompletion",
    ))
    commands = [
        ("gpu", "-threads=GPU0-Graphics0"),
        ("cpu", "-timers=" + cpu_timers),
        ("steady", "-region=Smoke11Steady -threads=GPU0-Graphics0 -timers=Frame"),
        ("stopped", "-region=Smoke11Stopped -threads=GPU0-Graphics0 -timers=Frame"),
    ]
    response = folder / "export.rsp"
    response.write_text("\n".join(f"TimingInsights.ExportTimingEvents {folder/name}.csv {columns} {args}"
                                  for name, args in commands))
    subprocess.run([str(EDITOR.with_name("UnrealInsights.exe")), f"-OpenTraceFile={trace}",
                    "-NoUI", "-AutoQuit", f"-ExecOnAnalysisCompleteCmd=@={response}",
                    f"-abslog={folder/'export.log'}"], check=True, timeout=150)
    return folder


def read_events(path):
    with path.open(encoding="utf-8-sig") as f:
        for r in csv.DictReader(f):
            yield (r["ThreadName"], r["TimerName"], float(r["StartTime"]), float(r["EndTime"]), int(r["Depth"]))


def analyze(trace, folder):
    pattern = r"region '(Smoke11\w+)' \[([\d.]+) \.\. ([\d.]+)\]"
    regions = {label: (float(a), float(b)) for label, a, b in
               re.findall(pattern, (folder/"export.log").read_text(encoding="utf-8", errors="replace"))}
    steady = regions["Smoke11Steady"]
    stopped = regions["Smoke11Stopped"]
    stats = defaultdict(list)
    def add(name, start, end):
        stats[name].append((end-start)*1000)
    cpu = list(read_events(folder/"cpu.csv"))
    destroy = [a for _, n, a, _, _ in cpu if n == "Smoke11_DestroyActor"]
    stacks = defaultdict(list)
    first_tick = None
    for thread, name, a, b, depth in cpu:
        if thread.startswith("GPU"):
            continue
        stack = stacks[thread]
        while stack and (stack[-1][0] >= depth or stack[-1][2] <= a):
            stack.pop()
        parents = [entry[1] for entry in stack]
        stack.append((depth, name, b))
        if thread == "GameThread":
            if name in ("Smoke11_BeginPlay", "Smoke11_CreateRT", "Smoke11_InitializeMaterial", "Smoke11_DestroyActor"):
                add(name, a, b)
            if name == "ExecuteUbergraph_BP_VolumeSmokeContainer" and "ReceiveBeginPlay" in parents:
                add("BP.BeginPlayGraph", a, b)
            if name in ("BP_VolumeSmokeContainer_C_LoadSerialize","BP_VolumeSmokeContainer_C_PostLoad"):
                add(name, a, b)
            if destroy and name == "CollectGarbageInternal" and a > stopped[1] and not stats["WorldGC.FirstAfterStop"]:
                add("WorldGC.FirstAfterStop", a, b)
            if "DrawMaterialToRenderTarget" in parents and name in (
                "FShaderCompilingManager::FinishCompilation", "FShaderCompilingManager::BlockOnShaderMapCompletion"
            ) and first_tick is not None and a < steady[0]:
                add("Startup."+name,a,b)
            actor_tick = name in ("VolumeSmokeContainer11", "Smoke11_Tick")
            # Asset load timers may also use the actor name. Confirm the first runtime tick using the draw scope.
            if name == "DrawMaterialToRenderTarget" and name not in parents and first_tick is None:
                first_tick = a
                add("GT.FirstWriteRT",a,b)
            if steady[0] <= a and b <= steady[1]:
                if actor_tick: add("GT.ActorTick",a,b)
                if name == "DrawMaterialToRenderTarget" and name not in parents: add("GT.WriteRT",a,b)
                if name in ("RefreshLighting", "Smoke11_UpdateLight"): add("GT.Light",a,b)
        if steady[0] <= a and b <= steady[1]:
            if thread.startswith("RenderThread") and name == "DispatchCanvasRenderCommands":
                add("RT.DispatchCanvas",a,b)
            if thread.startswith("RenderThread") and "DispatchCanvasRenderCommands" in parents:
                if name == "CanvasDrawTiles" or (name.endswith("Buffer::InitRHI") and "CanvasDrawTiles" in parents):
                    add("RT."+name,a,b)
            if name == "MaterialDrawEvent" and "RHI_Translate" in parents:
                if "RenderTranslucency" in parents: add("RHI.TranslateVolumeDraw",a,b)
                if "DrawMaterialToRenderTarget" in parents: add("RHI.TranslateInputDraw",a,b)
    stack = []
    first = set()
    last_volume_end = None
    for _, name, a, b, depth in read_events(folder/"gpu.csv"):
        while stack and stack[-1][0]>=depth: stack.pop()
        parents = [n for _, n in stack]
        stack.append((depth, name))
        metric = None
        if name == "DrawMaterialToRenderTarget": metric="GPU.WriteRTPass"
        elif name == "MaterialDrawEvent":
            if "DrawMaterialToRenderTarget" in parents: metric="GPU.InputMaterial"
            elif "RenderTranslucency" in parents: metric="GPU.OutputMaterial"
        elif name == "RenderTranslucency": metric="GPU.TranslucencyPass"
        elif name == "Lights" and "Scene" in parents: metric="GPU.LightsPass"
        if not metric: continue
        if metric == "GPU.OutputMaterial": last_volume_end = b
        if metric not in first and (first_tick is not None and a >= first_tick):
            first.add(metric)
            add("First."+metric,a,b)
        if steady[0]<=a and b<=steady[1]: add(metric,a,b)
        if stopped[0]<=a and b<=stopped[1]: add("Stopped."+metric,a,b)
    if destroy and last_volume_end is not None:
        add("Tail.LastVolumeDrawEndMinusDestroy",destroy[0],last_volume_end)
    return stats


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("folder",type=Path)
    parser.add_argument("--reuse",action="store_true")
    args=parser.parse_args()
    root=args.folder.resolve()
    with (root/"Stages.csv").open("w",newline="") as f:
        writer=csv.writer(f)
        writer.writerow(["capture","stage","events","median_ms","p95_ms"])
        for trace in sorted(root.glob("*.utrace")):
            folder=root/"Events"/trace.stem
            if not args.reuse: folder=export(trace)
            for label,values in sorted(analyze(trace,folder).items()):
                if values:
                    writer.writerow([trace.stem,label,len(values),round(statistics.median(values),6),
                                     round(sorted(values)[(95*len(values)+99)//100-1],6)])
            f.flush()
            print(trace.stem,flush=True)


if __name__ == "__main__":
    main()
