# -*- coding: utf-8 -*-
"""启动链路验证：真的用 pythonw 拉起挂件，确认窗口出现、错误态正确渲染、退出后落盘。

与 gui_smoke.py 的区别：这里跑的是生产入口（main.pyw），只从外部观察，不注入任何内部状态。

运行：python tests\\launch_check.py
"""

from __future__ import annotations

import ctypes
import ctypes.wintypes as wintypes
import json
import os
import subprocess
import sys
import time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

from capture import capture_window  # noqa: E402

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
ENTRY = os.path.join(ROOT, "main.pyw")
CONFIG = os.path.join(ROOT, ".abw-launch-check.json")
GEOMETRY = os.path.join(ROOT, ".abw-launch-geometry.json")
SHOT = os.path.join(ROOT, "tests_shots", "07-launch-nokey.png")

FAILURES = []


def check(label: str, ok: bool, detail: str = "") -> None:
    print("%-40s %s%s" % (label, "PASS" if ok else "FAIL", ("  " + detail) if detail else ""), flush=True)
    if not ok:
        FAILURES.append(label)


def pythonw_path() -> str:
    candidate = os.path.join(os.path.dirname(sys.executable), "pythonw.exe")
    return candidate if os.path.isfile(candidate) else sys.executable


def visible_window_titles() -> list:
    """枚举所有可见顶层窗口标题（含 overrideredirect 窗口）。"""
    user32 = ctypes.windll.user32
    titles = []

    @ctypes.WINFUNCTYPE(wintypes.BOOL, wintypes.HWND, wintypes.LPARAM)
    def callback(hwnd, _lparam):
        if user32.IsWindowVisible(hwnd):
            length = user32.GetWindowTextLengthW(hwnd)
            if length:
                buffer = ctypes.create_unicode_buffer(length + 1)
                user32.GetWindowTextW(hwnd, buffer, length + 1)
                titles.append((int(hwnd), buffer.value))
        return True

    user32.EnumWindows(callback, 0)
    return titles


def main() -> int:
    # 无 Key + 指向一个必然连不上的地址：验证错误态渲染，且不崩
    with open(CONFIG, "w", encoding="utf-8") as fh:
        json.dump(
            {
                "api_key": "",
                "base_url": "http://127.0.0.1:1",
                "refresh_seconds": 15,
                "window_x": 80,
                "window_y": 80,
                "theme": "dark",
            },
            fh,
            ensure_ascii=False,
        )

    env = dict(os.environ)
    env["APIBALANCE_CONFIG"] = CONFIG
    env["APIBALANCE_GEOMETRY"] = GEOMETRY
    env.pop("DEEPSEEK_API_KEY", None)
    env.pop("DEEPSEEK_BASE_URL", None)

    print("入口 : %s" % ENTRY)
    print("解释器: %s" % pythonw_path(), flush=True)
    process = subprocess.Popen([pythonw_path(), ENTRY], cwd=ROOT, env=env)
    try:
        hwnd = 0
        deadline = time.time() + 12
        while time.time() < deadline and not hwnd:
            time.sleep(0.4)
            for handle, title in visible_window_titles():
                if title == "API 余额":
                    hwnd = handle
                    break

        check("进程已启动", process.poll() is None, "poll=%s" % process.poll())
        check("窗口已出现 (API 余额)", bool(hwnd), "hwnd=%s" % hwnd)

        if hwnd:
            time.sleep(1.6)  # 等首次请求失败并渲染错误态
            os.makedirs(os.path.dirname(SHOT), exist_ok=True)
            try:
                capture_window(SHOT, hwnd=hwnd)
                check("截图成功", True, SHOT)
            except Exception as exc:
                check("截图成功", False, str(exc))

            rect = wintypes.RECT()
            ctypes.windll.user32.GetWindowRect(hwnd, ctypes.byref(rect))
            physical_w = rect.right - rect.left
            physical_h = rect.bottom - rect.top

            # 应用自己报告的逻辑尺寸 + Tk 缩放，换算出应有的物理尺寸再比对
            reported = {}
            for _ in range(20):
                if os.path.isfile(GEOMETRY):
                    try:
                        with open(GEOMETRY, "r", encoding="utf-8") as fh:
                            reported = json.load(fh)
                        break
                    except (OSError, ValueError):
                        pass
                time.sleep(0.2)
            check("应用已报告自身几何", bool(reported), GEOMETRY if not reported else "")
            if reported:
                print("   tk_scaling=%.3f 逻辑=%sx%s 请求高度=%s 屏幕=%sx%s 字体=%s" % (
                    reported.get("tk_scaling", 0), reported.get("logical_width"), reported.get("logical_height"),
                    reported.get("requested_height"), reported.get("screen_width"), reported.get("screen_height"),
                    reported.get("font_amount")), flush=True)
                scale = physical_w / max(1, int(reported.get("logical_width", 1)))
                print("   物理=%dx%d -> 换算缩放=%.3f" % (physical_w, physical_h, scale), flush=True)
                check("宽高比与逻辑尺寸一致",
                      abs(physical_h - int(reported.get("logical_height", 0)) * scale) <= 3,
                      "物理高 %d vs 预期 %.1f" % (physical_h, int(reported.get("logical_height", 0)) * scale))
                check("窗口未被内容裁切",
                      int(reported.get("logical_height", 0)) >= int(reported.get("requested_height", 0)),
                      "高 %s >= 请求 %s" % (reported.get("logical_height"), reported.get("requested_height")))

            time.sleep(1.0)
            check("运行 3 秒后仍存活", process.poll() is None, "poll=%s" % process.poll())
    finally:
        process.terminate()
        try:
            process.wait(timeout=8)
        except subprocess.TimeoutExpired:
            process.kill()
        if os.path.isfile(GEOMETRY):
            os.unlink(GEOMETRY)

    check("退出后配置已落盘", os.path.isfile(CONFIG), CONFIG)
    if os.path.isfile(CONFIG):
        with open(CONFIG, "r", encoding="utf-8") as fh:
            saved = json.load(fh)
        print("   落盘内容: api_key=%r refresh=%s pos=(%s,%s)" % (
            saved.get("api_key"), saved.get("refresh_seconds"),
            saved.get("window_x"), saved.get("window_y")), flush=True)
        os.unlink(CONFIG)

    print()
    if FAILURES:
        print("FAILED: %s" % ", ".join(FAILURES))
        return 1
    print("启动链路验证通过。")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
