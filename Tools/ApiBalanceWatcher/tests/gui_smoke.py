# -*- coding: utf-8 -*-
"""GUI 冒烟测试：真的把悬浮窗拉起来，跑完整刷新链路并截图。

覆盖：首次渲染、金额/状态文案、折叠展开、拖动后位置记忆、离线降级、
      悬浮提示、设置对话框构建、退出落盘。

运行：python tests\\gui_smoke.py
截图落在 tests_shots\\ 下（不属于运行时产物）。
"""

from __future__ import annotations

import os
import sys
import time
import tkinter as tk

sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

from apibalance import config as config_mod  # noqa: E402
from apibalance import theme as theme_mod  # noqa: E402
from apibalance.ui import BalanceWatcher  # noqa: E402
from capture import capture_window  # noqa: E402
from mock_server import MockBalanceServer  # noqa: E402

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SHOTS = os.path.join(ROOT, "tests_shots")

FAILURES = []


def check(label: str, condition: bool, detail: str = "") -> None:
    print("%-46s %s%s" % (label, "PASS" if condition else "FAIL", ("  " + detail) if detail else ""), flush=True)
    if not condition:
        FAILURES.append(label)


def pump(app: BalanceWatcher, seconds: float) -> None:
    """跑 Tk 事件循环若干秒，让后台线程的结果经由队列回到界面。"""
    deadline = time.time() + seconds
    while time.time() < deadline:
        app.root.update()
        time.sleep(0.02)


def shot(app: BalanceWatcher, name: str) -> None:
    app.root.update_idletasks()
    app.root.update()
    hwnd = int(app.root.winfo_id())
    try:
        parent = int(str(app.root.wm_frame()), 0)  # wm_frame 返回的是 '0x....' 十六进制
    except Exception:
        parent = 0
    os.makedirs(SHOTS, exist_ok=True)
    target = os.path.join(SHOTS, name + ".png")
    try:
        capture_window(target, hwnd=hwnd)
        print("   截图(内容层) -> %s" % target, flush=True)
    except Exception as exc:
        print("   截图(内容层)失败(%s)，改用顶层句柄" % exc, flush=True)
        try:
            capture_window(target, hwnd=parent)
            print("   截图(顶层) -> %s" % target, flush=True)
        except Exception as exc2:
            print("   截图失败: %s" % exc2, flush=True)


def build_cfg(base_url: str, **overrides):
    cfg = dict(config_mod.DEFAULTS)
    cfg.update(
        {
            "api_key": "sk-mock-key",
            "base_url": base_url,
            "refresh_seconds": 30,
            "low_threshold": 10.0,
            "critical_threshold": 3.0,
            "theme": "dark",
            "opacity": 0.96,
            "timeout_seconds": 5,
            "window_x": 60,
            "window_y": 60,
        }
    )
    cfg.update(overrides)
    return config_mod.normalize(cfg)


def main() -> int:
    os.environ[config_mod.ENV_CONFIG_PATH] = os.path.join(ROOT, ".abw-gui-smoke.json")
    server = MockBalanceServer("ok").start()
    app = None
    try:
        cfg = build_cfg(server.base_url)
        app = BalanceWatcher(cfg)
        app.refresh_now()  # 与 main.py 的 run() 一致：首次刷新在进入事件循环前发起
        pump(app, 2.0)

        # 1) 首次刷新成功
        check("首次刷新成功", app.last_ok is not None and bool(app.last_ok.ok),
              app.result.error_message if app.result else "无结果")
        check("金额渲染为 ¥128.60", app.amount_label.cget("text") == "¥128.60", app.amount_label.cget("text"))
        check("状态栏显示更新时间", "更新" in app.status_label.cget("text"), app.status_label.cget("text"))
        check("状态点=正常绿", app.dot.cget("fg").lower() == app.palette["ok"].lower(), app.dot.cget("fg"))
        check("折叠态金额同步", app.amount_small.cget("text") == "¥128.60", app.amount_small.cget("text"))
        check("窗口宽度 236", app.root.winfo_width() == 236, str(app.root.winfo_width()))
        shot(app, "01-normal")

        # 2) 悬停提示
        app._show_tooltip()
        app.root.update()
        tooltip_text = app._tooltip_text()
        check("提示含充值/赠送明细", "充值" in tooltip_text and "赠送" in tooltip_text, tooltip_text.replace("\n", " | "))
        if app._tooltip is not None:
            app._tooltip.update_idletasks()
            try:
                capture_window(os.path.join(SHOTS, "02-tooltip.png"), hwnd=int(app._tooltip.winfo_id()))
            except Exception as exc:
                print("   提示截图失败: %s" % exc, flush=True)
        app._destroy_tooltip()

        # 3) 折叠 / 展开
        app.toggle_collapsed()
        pump(app, 0.4)
        check("折叠后宽度 150", app.root.winfo_width() == 150, str(app.root.winfo_width()))
        check("折叠后高度贴合内容", app.root.winfo_height() <= 40, str(app.root.winfo_height()))
        shot(app, "03-collapsed")
        app.toggle_collapsed()
        pump(app, 0.4)
        check("展开后宽度 236", app.root.winfo_width() == 236, str(app.root.winfo_width()))
        check("展开后高度恢复", app.root.winfo_height() > 120, str(app.root.winfo_height()))

        # 4) 拖动位置记忆（走真实事件回调）
        class FakeEvent:
            def __init__(self, x, y):
                self.x_root, self.y_root = x, y

        start_x, start_y = app.root.winfo_x(), app.root.winfo_y()
        app._on_press(FakeEvent(500, 500))
        app._on_drag(FakeEvent(560, 540))
        app._on_release(FakeEvent(560, 540))
        pump(app, 0.3)
        check("拖动生效", (app.root.winfo_x(), app.root.winfo_y()) == (start_x + 60, start_y + 40),
              "%s -> %s" % ((start_x, start_y), (app.root.winfo_x(), app.root.winfo_y())))
        check("位置已写回配置", app.cfg["window_x"] == start_x + 60 and app.cfg["window_y"] == start_y + 40)

        # 5) 低余额分档：直接换 mock 数据重刷
        server.set_mode("multi")
        app.refresh_now()
        pump(app, 2.0)
        check("多币种取人民币为主", app.amount_label.cget("text") == "¥6.40", app.amount_label.cget("text"))
        check("低余额文案", "偏低" in app.status_label.cget("text"), app.status_label.cget("text"))
        check("低余额用黄色", app.dot.cget("fg").lower() == app.palette["warn"].lower(), app.dot.cget("fg"))
        check("次要币种单独一行", "USD" in app.extra_label.cget("text"), app.extra_label.cget("text"))
        shot(app, "04-low-multi")

        # 6) 离线降级
        server.set_mode("401")
        app.refresh_now()
        pump(app, 2.0)
        check("鉴权失败分类正确", app.result is not None and app.result.error_kind == "auth",
              app.result.error_kind if app.result else "无结果")
        check("离线仍显示上次金额", app.amount_label.cget("text") == "¥6.40", app.amount_label.cget("text"))
        check("离线文案", "离线" in app.status_label.cget("text"), app.status_label.cget("text"))
        check("已进入退避", app.next_delay == 30.0, str(app.next_delay))
        shot(app, "05-offline")

        # 7) 设置对话框：构建 + 保存后回灌到挂件
        app.open_settings()
        pump(app, 0.5)
        dialogs = [w for w in app.root.winfo_children() if isinstance(w, tk.Toplevel)]
        check("设置窗已创建", len(dialogs) == 1, str(len(dialogs)))
        if dialogs:
            dialog = dialogs[0]
            settings = getattr(dialog, "settings", None)
            check("拿到设置窗对象", settings is not None)
            try:
                capture_window(os.path.join(SHOTS, "06-settings.png"), hwnd=int(dialog.winfo_id()))
            except Exception as exc:
                print("   设置窗截图失败: %s" % exc, flush=True)
            if settings is not None:
                settings.key_var.set("sk-updated-key")
                settings.interval_var.set("5 分钟")
                settings.low_var.set("25")
                settings.critical_var.set("12")
                settings.theme_var.set("午夜")
                settings.opacity_var.set(70.0)
                settings.topmost_var.set(False)
                settings.save()
                pump(app, 0.6)
                check("Key 已回灌", app.cfg["api_key"] == "sk-updated-key", app.cfg["api_key"])
                check("刷新间隔已回灌", app.cfg["refresh_seconds"] == 300, str(app.cfg["refresh_seconds"]))
                check("阈值已回灌", (app.cfg["low_threshold"], app.cfg["critical_threshold"]) == (25.0, 12.0),
                      "%s/%s" % (app.cfg["low_threshold"], app.cfg["critical_threshold"]))
                check("主题已切换", app.cfg["theme"] == "midnight", app.cfg["theme"])
                check("主题色已应用", app.dot.cget("bg").lower() == theme_mod.palette("midnight")["bg"].lower(),
                      app.dot.cget("bg"))
                check("不透明度已应用", abs(float(app.root.attributes("-alpha")) - 0.7) < 0.01,
                      str(app.root.attributes("-alpha")))
                check("置顶已取消", not bool(app.root.attributes("-topmost")))
                check("设置窗已关闭", not any(isinstance(w, tk.Toplevel) for w in app.root.winfo_children()))
                app.cfg["theme"] = "dark"
                app._set_theme("dark")
                app.root.attributes("-alpha", 0.96)
                app.root.attributes("-topmost", True)
        pump(app, 0.3)

        # 8) 退出落盘
        app.quit()
        check("退出后配置文件存在", os.path.isfile(config_mod.config_path()), config_mod.config_path())
        app = None
    finally:
        if app is not None:
            try:
                app.quit()
            except Exception:
                pass
        server.stop()
        for path in (config_mod.config_path(),):
            if os.path.isfile(path):
                try:
                    os.unlink(path)
                except OSError:
                    pass

    print()
    if FAILURES:
        print("FAILED: %d 项 -> %s" % (len(FAILURES), ", ".join(FAILURES)))
        return 1
    print("全部 GUI 冒烟检查通过，截图见 %s" % SHOTS)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
