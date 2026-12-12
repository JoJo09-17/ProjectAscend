"""Compare full-resolution DevelopmentMap charge captures (Python, OpenEXR, NumPy).

Pass the reference and replay PIE report paths. A missing frame, pose mismatch,
nonempty release, or any unequal channel value fails the comparison.
"""
import argparse
import json
from pathlib import Path

import numpy as np
import OpenEXR


def read_report(path):
    report = json.loads(path.read_text(encoding="utf-8-sig"))
    if report["status"] != "passed":
        raise ValueError(f"PIE failed in {path}")
    return report


def compare_pixels(reference, replay, released):
    with OpenEXR.File(str(reference), separate_channels=True) as a, OpenEXR.File(str(replay), separate_channels=True) as b:
        channels = a.channels()
        if set(channels) != set(b.channels()):
            raise ValueError(f"Different channel layout in {reference.name}")
        mask = None
        for key, channel in channels.items():
            left, right = channel.pixels, b.channels()[key].pixels
            if left.shape != right.shape or left.dtype != right.dtype:
                raise ValueError(f"Different pixel format in {reference.name}")
            if not np.isfinite(left).all() or not np.isfinite(right).all():
                raise ValueError(f"Nonfinite pixels in {reference.name}")
            if released:
                clear = int(key == "A")
                if np.any(left != clear) or np.any(right != clear):
                    raise ValueError(f"Uncleared {key} channel in {reference.name}")
            mismatch = left != right
            mask = mismatch if mask is None else mask | mismatch
        return int(np.count_nonzero(mask))


def compare(reference, replay):
    a, b = map(read_report, (reference, replay))
    dirs = [Path(r["output_dir"]) for r in (a, b)]
    results = {}
    pose_error = 0.0
    for frame in range(1, 145):
        for report in (a, b):
            if report["cases"][frame-1]["name"] != f"Held frame {frame}":
                raise ValueError(f"Missing frame {frame}")
        left, right = (r["cases"][frame-1] for r in (a, b))
        for key in ("yaw", "camera", "viewport", "fov", "time"):
            if left[key] != right[key]:
                raise ValueError(f"Different {key} on frame {frame}")
        pose_error = max(pose_error, float(np.linalg.norm(np.subtract(left["tip"], right["tip"]))))
        for prefix in ("field", "layer"):
            name = f"{prefix}{frame}.exr"
            results[name] = compare_pixels(*(folder/name for folder in dirs), False)
    for name in ("field_release.exr", "layer_release.exr"):
        results[name] = compare_pixels(*(folder/name for folder in dirs), True)
    return dict(reference=str(reference), replay=str(replay), max_tip_error_cm=pose_error,
                identical=pose_error < 1e-7 and not any(results.values()), differing_pixels=results)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("reference", type=Path)
    parser.add_argument("replay", type=Path)
    parser.add_argument("--output", type=Path, required=True)
    args = parser.parse_args()
    result = compare(args.reference, args.replay)
    args.output.write_text(json.dumps(result, indent=2))
    print(f"Identical: {result['identical']}, max tip error: {result['max_tip_error_cm']:.3g} cm")
    raise SystemExit(0 if result["identical"] else 1)
