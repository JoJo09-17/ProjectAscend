# -*- coding: utf-8 -*-
"""一键跑全部测试：单测 + GUI 冒烟。

运行：python tests\\run_all.py
"""

from __future__ import annotations

import os
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)

STEPS = (
    ("单元测试", [sys.executable, "-u", "-m", "unittest", "discover", "-s", "tests", "-p", "selftest.py", "-v"]),
    ("GUI 冒烟", [sys.executable, "-u", os.path.join("tests", "gui_smoke.py")]),
    ("启动链路", [sys.executable, "-u", os.path.join("tests", "launch_check.py")]),
)


def main() -> int:
    failed = []
    for name, command in STEPS:
        print("=" * 60)
        print("== %s" % name)
        print("=" * 60, flush=True)
        completed = subprocess.run(command, cwd=ROOT)
        if completed.returncode != 0:
            failed.append(name)
        print()
    if failed:
        print("失败：%s" % "、".join(failed))
        return 1
    print("全部通过。")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
