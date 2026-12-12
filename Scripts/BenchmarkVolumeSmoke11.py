"""Benchmark VolumeSmoke11 with the editor closed. Use --compare-light for paired runs."""
import argparse
import csv
import shutil
import statistics
import subprocess
from datetime import datetime
from pathlib import Path

PROJECT = Path(__file__).resolve().parents[1]
EDITOR = PROJECT.parent / "UnrealEngine/Engine/Binaries/Win64/UnrealEditor.exe"
METRICS = (
    "FrameTime", "GameThreadTime", "Exclusive/GameThread/TickActors",
    "GPUTime", "GPU/Translucency", "GPU/CanvasDrawTiles", "GPU/Lights",
)
ORDER = ("BP-1", "Cpp-1", "Empty-1", "Empty-2", "Cpp-2", "BP-2")


def capture(output, tag):
    variant = tag.split("-")[0]
    csv_dir = PROJECT / "Saved/Profiling/CSV"
    before = set(csv_dir.glob("*.csv"))
    screenshot = (output / f"{tag}.png").as_posix()
    subprocess.run([
        str(EDITOR), str(PROJECT / "ProjectAscend.uproject"),
        f"/Game/Maps/Benchmarks/VolumeSmoke11_{variant}", "-game",
        "-RenderOffscreen", "-ResX=1280", "-ResY=720", "-windowed", "-nosound",
        "-novsync", "-unattended", "-NoScreenMessages", "-NoSplash", "-csvGpuStats",
        "-csvCompression=0", "-ExitAfterCsvProfiling",
        "-ExecCmds=t.MaxFPS 0,r.VSync 0,r.DynamicRes.OperationMode 0,r.ScreenPercentage 100,csvprofile frames=1100",
        f"-csvExecCmds=350:shot filename={screenshot} -nosuffix",
        f"-abslog={output / (tag + '.log')}",
    ], cwd=PROJECT, check=True, timeout=240)
    generated = set(csv_dir.glob("*.csv")) - before
    if len(generated) != 1:
        raise RuntimeError(f"Expected one new UE capture for {tag}, found {generated}")
    shutil.copy2(generated.pop(), output / f"{tag}.csv")


def summarize(output, order=ORDER):
    with (output / "summary.csv").open("w", newline="") as report:
        writer = csv.writer(report)
        writer.writerow(["run", "metric", "frames", "median_ms", "p95_ms"])
        for tag in order:
            with (output / f"{tag}.csv").open() as capture_file:
                frames = list(csv.DictReader(capture_file))[500:1050]
            if len(frames) != 550:
                raise RuntimeError(f"Incomplete capture for {tag}")
            for metric in METRICS:
                if metric not in frames[0]:
                    # UE omits passes which never ran, e.g. canvas in the empty map.
                    continue
                values = [float(frame[metric]) for frame in frames]
                writer.writerow([tag, metric, len(values), round(statistics.median(values), 5),
                                 round(statistics.quantiles(values, n=100)[94], 5)])


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--compare-light", action="store_true")
    args = parser.parse_args()
    order = ORDER
    if args.compare_light:
        first = ("BP", "BPNoLight", "CppNoLight", "Cpp", "Empty", "EmptyNoLight")
        order = [f"{name}-1" for name in first] + [f"{name}-2" for name in reversed(first)]
    folder = PROJECT / "Saved/Profiling/VolumeSmoke11" / datetime.now().strftime("%Y%m%d-%H%M%S")
    folder.mkdir(parents=True)
    for run in order:
        print(f"Capturing {run}", flush=True)
        capture(folder, run)
    summarize(folder, order)
    print(folder / "summary.csv")
