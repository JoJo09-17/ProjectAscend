"""Capture VolumeSmoke11 lifecycles to Unreal Insights using the benchmark camera."""
import argparse
import subprocess
from pathlib import Path

from BenchmarkVolumeSmoke11 import EDITOR, PROJECT


def capture(folder, tag):
    variant = tag.split("-")[0]
    trace = folder / (tag + ".utrace")
    commands = [
        "r.ShowMaterialDrawEvents 1", "r.EmitMeshDrawEvents 1", "r.RDG.Events 3",
        "r.ProfileGPU.ShowUI 0", "r.ProfileGPU.UnicodeOutput 0",
        "r.VSync 0", "t.MaxFPS 0", "r.DynamicRes.OperationMode 0",
        "r.ScreenPercentage 100", "csvprofile frames=500",
    ]
    schedule = [
        "60:profilegpu", "140:Trace.RegionBegin Smoke11Steady", "340:Trace.RegionEnd Smoke11Steady",
        "370:Ascend.StopSmoke11Benchmark", "395:Trace.RegionBegin Smoke11Stopped",
        "455:Trace.RegionEnd Smoke11Stopped", "465:obj gc",
    ]
    subprocess.run([
        str(EDITOR), str(PROJECT / "ProjectAscend.uproject"),
        "/Game/Maps/Benchmarks/VolumeSmoke11_" + variant, "-game", "-windowed",
        "-ResX=1280", "-ResY=720", "-RenderOffscreen", "-nosound", "-novsync",
        "-unattended", "-NoScreenMessages", "-ExitAfterCsvProfiling",
        "-statnamedevents", "-verbosenamedevents",
        "-trace=cpu,gpu,frame,bookmark,region,loadtime,object",
        "-tracefile=" + str(trace), "-abslog=" + str(folder / (tag + ".log")),
        "-ini:Engine:[SystemSettings]:r.ShowMaterialDrawEvents=1",
        "-ini:Engine:[SystemSettings]:r.EmitMeshDrawEvents=1",
        "-ini:Engine:[SystemSettings]:r.RDG.Events=3",
        "-ExecCmds=" + ",".join(commands), "-csvExecCmds=" + ",".join(schedule),
    ], cwd=PROJECT, check=True, timeout=240)
    if not trace.is_file():
        raise RuntimeError(f"Missing trace for {tag}")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("folder", type=Path)
    parser.add_argument("tags", nargs="+")
    args = parser.parse_args()
    args.folder = args.folder.resolve()
    args.folder.mkdir(parents=True, exist_ok=True)
    for tag in args.tags:
        print("Tracing", tag, flush=True)
        capture(args.folder, tag)
