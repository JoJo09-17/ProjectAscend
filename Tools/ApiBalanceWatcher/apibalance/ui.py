# -*- coding: utf-8 -*-
"""桌面悬浮余额挂件（tkinter，零第三方依赖）。

交互约定：
    左键拖动  移动位置（自动记忆）
    单击      立即刷新
    双击      折叠 / 展开
    右键      菜单（刷新、设置、透明度、置顶、自启、退出）
"""

from __future__ import annotations

import os
import queue
import subprocess
import sys
import threading
import time
import tkinter as tk
from tkinter import messagebox
from typing import Any, Dict, List, Optional, Tuple

from . import config as config_mod
from . import theme as theme_mod
from . import winapi
from .client import BalanceResult, fetch_balance

WINDOW_WIDTH = 236
COLLAPSED_WIDTH = 150
MIN_HEIGHT = 20  # 折叠态真实内容约 38px，下限只用来挡住 0/1 这类退化值
MAX_HEIGHT = 420
CORNER_RADIUS = 14
TOOLTIP_DELAY_MS = 450

# 连续失败时的退避阶梯（秒），成功一次后立即回到正常周期
BACKOFF_STEPS = (30, 60, 120, 300, 600, 900)

STATE_COLORS = {
    "normal": "ok",
    "low": "warn",
    "critical": "danger",
    "depleted": "danger",
}

DEFAULT_HEIGHT_EXPANDED = 172
DEFAULT_HEIGHT_COLLAPSED = 84


class WidgetProxy:
    """设置窗需要的窗口句柄代理。

    直接把 BalanceWatcher 交给 tkinter 会找不到 .tk，所以这里只暴露设置窗真正用到的
    几个窗口调用，其余属性（例如 _toggle_autostart）转发给挂件本身。
    """

    def __init__(self, watcher: "BalanceWatcher") -> None:
        self._watcher = watcher
        self.tk = watcher.root

    def __getattr__(self, name):
        return getattr(self._watcher, name)

    # 以下转发给 Tk 根窗口
    def winfo_x(self):
        return self.tk.winfo_x()

    def winfo_y(self):
        return self.tk.winfo_y()

    def winfo_width(self):
        return self.tk.winfo_width()

    def winfo_height(self):
        return self.tk.winfo_height()

    def attributes(self, *args):
        return self.tk.attributes(*args)

    def winfo_toplevel(self):
        return self.tk.winfo_toplevel()


def _human_ago(delta: float) -> str:
    delta = max(0.0, delta)
    if delta < 20:
        return "刚刚更新"
    if delta < 60:
        return "%d 秒前" % int(delta)
    if delta < 3600:
        return "%d 分钟前" % int(delta / 60)
    if delta < 86400:
        return "%d 小时前" % int(delta / 3600)
    return "%d 天前" % int(delta / 86400)


def _human_countdown(seconds: float) -> str:
    seconds = max(0, int(seconds))
    if seconds < 60:
        return "%ds 后重试" % seconds
    return "%dm 后重试" % int(round(seconds / 60.0))


class BalanceWatcher:
    def __init__(self, cfg: Dict[str, Any]) -> None:
        self.cfg = config_mod.normalize(cfg)
        self.result: Optional[BalanceResult] = None
        self.last_ok: Optional[BalanceResult] = None
        self.last_ok_at: float = 0.0
        self.fail_streak = 0
        self.next_delay = float(self.cfg["refresh_seconds"])
        self.fetching = False
        self._results: "queue.Queue[BalanceResult]" = queue.Queue()
        self._collapsed_ui = False
        self._extra_visible = False
        self._resizing = False
        self._fetch_timer: Optional[str] = None  # 下一次刷新的定时器
        self._tick_timer: Optional[str] = None  # 每秒界面心跳
        self._poll_timer: Optional[str] = None  # 结果消费心跳
        self._drag = {"x": 0, "y": 0, "moved": False, "cx": 0, "cy": 0}
        self._tooltip: Optional[tk.Toplevel] = None
        self._tooltip_timer: Optional[str] = None
        self._buttons: List[Tuple[tk.Label, str, str]] = []

        self.root = tk.Tk()
        self.root.title("API 余额")
        self.root.overrideredirect(True)
        self.root.configure(bg=self.palette["border"])
        self.root.attributes("-topmost", bool(self.cfg["always_on_top"]))

        self.font_family = theme_mod.pick_font_family(self.root)
        self.widget = WidgetProxy(self)  # 交给设置窗用的窗口句柄
        self._build_fonts()
        self._build_ui()
        self.root.update_idletasks()
        self._place_window()
        self._apply_native_effects()
        self._apply_region()
        self._bind_events()
        self._tick()
        self._poll_results()

    # ------------------------------------------------------------------ 主题
    @property
    def palette(self) -> Dict[str, str]:
        return theme_mod.palette(self.cfg["theme"])

    def _window_is_dark(self) -> bool:
        return self.cfg["theme"] != "light"

    def _build_fonts(self) -> None:
        size, style = theme_mod.FONT_TITLE
        self.f_title = (self.font_family, size, style)
        size, style = theme_mod.FONT_AMOUNT
        self.f_amount = (self.font_family, size, style)
        size, style = theme_mod.FONT_SMALL
        self.f_small = (self.font_family, size, style)
        size, style = theme_mod.FONT_TINY
        self.f_tiny = (self.font_family, size, style)

    # -------------------------------------------------------------------- UI
    def _build_ui(self) -> None:
        p = self.palette
        self.outer = tk.Frame(self.root, bg=p["border"])
        self.outer.pack(fill="both", expand=True, padx=1, pady=1)
        self.body = tk.Frame(self.outer, bg=p["bg"])
        self.body.pack(fill="both", expand=True)

        self.expanded = tk.Frame(self.body, bg=p["bg"])
        self.collapsed = tk.Frame(self.body, bg=p["bg"])

        self._build_expanded()
        self._build_collapsed()
        self._show_expanded(not self.cfg["start_collapsed"])

    def _build_expanded(self) -> None:
        p = self.palette
        pad = tk.Frame(self.expanded, bg=p["bg"])
        pad.pack(fill="both", expand=True, padx=11, pady=(8, 9))

        header = tk.Frame(pad, bg=p["bg"])
        header.pack(fill="x")
        self.dot = tk.Label(header, text="●", font=self.f_small, bg=p["bg"], fg=p["accent"])
        self.dot.pack(side="left")
        self.title_label = tk.Label(
            header, text="DeepSeek 余额", font=self.f_title, bg=p["bg"], fg=p["fg_dim"], anchor="w"
        )
        self.title_label.pack(side="left", padx=(5, 0))
        self.btn_refresh = self._hover_label(header, "刷新", self.f_small, p["fg_dim"], p["accent"], self.refresh_now)
        self.btn_refresh.pack(side="right", padx=(4, 0))
        self.btn_quit = self._hover_label(header, "✕", self.f_small, p["fg_faint"], p["danger"], self.quit)
        if self.cfg["show_quit_button"]:
            self.btn_quit.pack(side="right", padx=(6, 0))

        self.amount_label = tk.Label(pad, text="--", font=self.f_amount, bg=p["bg"], fg=p["fg"], anchor="w")
        self.amount_label.pack(fill="x", pady=(3, 0))

        self.extra_label = tk.Label(
            pad, text="", font=self.f_tiny, bg=p["bg"], fg=p["fg_dim"], anchor="w", justify="left", wraplength=212
        )

        self.bar = tk.Frame(pad, bg=p["bg"])
        self.bar.pack(fill="x", pady=(4, 0))
        self.status_label = tk.Label(
            self.bar,
            text="等待首次同步",
            font=self.f_tiny,
            bg=p["bg"],
            fg=p["fg_faint"],
            anchor="w",
            justify="left",
        )
        self.status_label.pack(side="left", fill="x", expand=True)
        self.source_label = tk.Label(self.bar, text="", font=self.f_tiny, bg=p["bg"], fg=p["fg_faint"], anchor="e")
        self.source_label.pack(side="right", padx=(6, 0))

    def _build_collapsed(self) -> None:
        p = self.palette
        row = tk.Frame(self.collapsed, bg=p["bg"])
        row.pack(fill="both", expand=True, padx=10, pady=6)
        self.dot_small = tk.Label(row, text="●", font=self.f_tiny, bg=p["bg"], fg=p["accent"])
        self.dot_small.pack(side="left")
        self.amount_small = tk.Label(row, text="--", font=self.f_title, bg=p["bg"], fg=p["fg"])
        self.amount_small.pack(side="left", padx=(5, 0))

    def _hover_label(self, parent, text, font, normal: str, active: str, command) -> tk.Label:
        label = tk.Label(parent, text=text, font=font, bg=self.palette["bg"], fg=normal, cursor="hand2")
        label.bind("<Enter>", lambda _e: label.configure(fg=active))
        label.bind("<Leave>", lambda _e: label.configure(fg=normal))
        label.bind("<Button-1>", lambda _e: command())
        self._buttons.append((label, normal, active))
        return label

    # --------------------------------------------------------------- 窗口控制
    def _place_window(self) -> None:
        """首次定位：按最终内容尺寸算，避免启动瞬间闪一次大窗。"""
        expanded_height = self._measure_expanded_height()
        height = self._measure_height()
        width = self._current_width()
        area = winapi.work_area(self.root)
        x = self.cfg.get("window_x")
        y = self.cfg.get("window_y")
        if x is None or y is None:
            x = area[2] - width - 24
            y = area[1] + 24
        x, y = winapi.clamp_to_work_area(int(x), int(y), width, max(height, expanded_height), area)
        self.root.geometry("%dx%d+%d+%d" % (width, height, x, y))

    def _measure_expanded_height(self) -> int:
        """展开态的内容高度（首帧可能还处于折叠态，需要临时量一次）。"""
        if not self._collapsed_ui:
            return self._measure_height()
        self.expanded.pack(fill="both", expand=True)
        self.collapsed.pack_forget()
        self.root.update_idletasks()
        height = self._measure_height()
        self.expanded.pack_forget()
        self.collapsed.pack(fill="both", expand=True)
        self.root.update_idletasks()
        return height

    def _is_collapsed(self) -> bool:
        return self._collapsed_ui

    def _current_width(self) -> int:
        return COLLAPSED_WIDTH if self._collapsed_ui else WINDOW_WIDTH

    def _measure_height(self) -> int:
        """取当前内容高度；只有拿到退化值时才回退到经验高度。"""
        requested = self.body.winfo_reqheight()
        if requested < 8 or requested > MAX_HEIGHT:
            requested = DEFAULT_HEIGHT_COLLAPSED if self._collapsed_ui else DEFAULT_HEIGHT_EXPANDED
        return int(max(MIN_HEIGHT, min(MAX_HEIGHT, requested)))

    def _resize_to_content(self) -> None:
        """切换折叠态后重新贴合内容。

        pack_forget/pack 之后 reqheight 不会立刻更新，跑完一轮完整事件才拿得到真实尺寸。
        """
        if self._resizing:
            return
        self._resizing = True
        try:
            self.root.update_idletasks()
            self.root.update()
            height = self._measure_height()
            self.root.geometry(
                "%dx%d+%d+%d" % (self._current_width(), height, self.root.winfo_x(), self.root.winfo_y())
            )
            self.root.update_idletasks()
            self.root.update()
            self._apply_region()
        finally:
            self._resizing = False

    def _resize_if_height_changed(self) -> None:
        """内容行数变化（例如多币种那行出现/消失）时同步窗口高度。"""
        if self._resizing:
            return
        height = self._measure_height()
        if abs(height - self.root.winfo_height()) > 1:
            self._resize_to_content()

    def _apply_region(self) -> None:
        try:
            winapi.set_rounded_region(self.root, self.root.winfo_width(), self.root.winfo_height(), CORNER_RADIUS)
        except Exception:
            pass

    def _apply_native_effects(self) -> None:
        try:
            winapi.apply_window_effects(self.root, self._window_is_dark(), float(self.cfg["opacity"]))
        except Exception:
            pass

    def _bind_events(self) -> None:
        for widget in (self.outer, self.body, self.expanded, self.collapsed, self.amount_label, self.bar):
            widget.bind("<Button-1>", self._on_press)
            widget.bind("<B1-Motion>", self._on_drag)
            widget.bind("<ButtonRelease-1>", self._on_release)
            widget.bind("<Button-3>", self._on_menu)
            widget.bind("<Double-Button-1>", self._on_double)
            widget.bind("<Enter>", self._on_enter)
            widget.bind("<Leave>", self._on_leave)
        self.root.bind("<Button-3>", self._on_menu)
        self.root.bind("<Escape>", lambda _e: self.quit())
        self.root.bind("<F5>", lambda _e: self.refresh_now())

    # ------------------------------------------------------------------ 拖动
    def _on_press(self, event) -> None:
        self._drag.update(x=event.x_root, y=event.y_root, moved=False, cx=self.root.winfo_x(), cy=self.root.winfo_y())

    def _on_drag(self, event) -> None:
        dx = event.x_root - self._drag["x"]
        dy = event.y_root - self._drag["y"]
        if abs(dx) > 2 or abs(dy) > 2:
            self._drag["moved"] = True
        self.root.geometry("+%d+%d" % (self._drag["cx"] + dx, self._drag["cy"] + dy))
        self.root.update_idletasks()

    def _on_release(self, _event) -> None:
        if self._drag["moved"]:
            self.cfg["window_x"] = self.root.winfo_x()
            self.cfg["window_y"] = self.root.winfo_y()
            config_mod.save(self.cfg)
            self._apply_region()
        else:
            self.refresh_now()

    def _on_double(self, _event) -> None:
        self.toggle_collapsed()

    def toggle_collapsed(self) -> None:
        self._show_expanded(self._is_collapsed())
        self._resize_to_content()

    def _show_expanded(self, expanded: bool) -> None:
        self._collapsed_ui = not expanded
        if expanded:
            self.collapsed.pack_forget()
            self.expanded.pack(fill="both", expand=True)
        else:
            self.expanded.pack_forget()
            self.collapsed.pack(fill="both", expand=True)
        self.root.update_idletasks()
        self._render()

    # ------------------------------------------------------------------ 菜单
    def _on_menu(self, event) -> None:
        p = self.palette
        menu = tk.Menu(
            self.root,
            tearoff=0,
            bg=p["bg_soft"],
            fg=p["fg"],
            activebackground=p["accent"],
            activeforeground="#ffffff",
            bd=0,
            font=self.f_small,
        )
        menu.add_command(label="立即刷新", command=self.refresh_now)
        menu.add_command(label="折叠 / 展开", command=self.toggle_collapsed)
        menu.add_separator()

        opacity_menu = tk.Menu(menu, tearoff=0, bg=p["bg_soft"], fg=p["fg"], activebackground=p["accent"])
        for label, value in (("100%", 1.0), ("95%", 0.95), ("90%", 0.9), ("85%", 0.85), ("75%", 0.75), ("60%", 0.6)):
            opacity_menu.add_command(label=label, command=lambda v=value: self._set_opacity(v))
        menu.add_cascade(label="透明度", menu=opacity_menu)

        theme_menu = tk.Menu(menu, tearoff=0, bg=p["bg_soft"], fg=p["fg"], activebackground=p["accent"])
        for label, value in (("深色", "dark"), ("午夜", "midnight"), ("浅色", "light")):
            theme_menu.add_command(label=label, command=lambda v=value: self._set_theme(v))
        menu.add_cascade(label="主题", menu=theme_menu)

        topmost_var = tk.BooleanVar(value=bool(self.cfg["always_on_top"]))
        menu.add_checkbutton(label="窗口置顶", variable=topmost_var, command=lambda: self._toggle_topmost(topmost_var))
        autostart_var = tk.BooleanVar(value=self._autostart_enabled())
        menu.add_checkbutton(
            label="开机自启", variable=autostart_var, command=lambda: self._toggle_autostart(autostart_var)
        )
        menu.add_separator()
        menu.add_command(label="设置…", command=self.open_settings)
        menu.add_command(label="打开配置目录", command=self._open_config_dir)
        menu.add_command(label="关于", command=self._about)
        menu.add_separator()
        menu.add_command(label="退出", command=self.quit)
        try:
            menu.tk_popup(event.x_root, event.y_root)
        finally:
            menu.grab_release()

    def _set_opacity(self, value: float) -> None:
        self.cfg["opacity"] = value
        try:
            self.root.attributes("-alpha", value)
        except Exception:
            pass
        config_mod.save(self.cfg)

    def _set_theme(self, name: str, force: bool = False) -> None:
        if name == self.cfg["theme"] and not force:
            return
        self.cfg["theme"] = name
        config_mod.save(self.cfg)
        p = self.palette
        self.root.configure(bg=p["border"])
        for frame in (self.outer, self.body, self.expanded, self.collapsed):
            frame.configure(bg=p["border"] if frame is self.outer else p["bg"])
        for widget in self._all_descendants(self.body):
            try:
                widget.configure(bg=p["bg"])
            except tk.TclError:
                pass
        for label, normal, _active in self._buttons:
            label.configure(fg=normal)
        self.title_label.configure(fg=p["fg_dim"])
        self.amount_label.configure(fg=p["fg"])
        self.amount_small.configure(fg=p["fg"])
        self.extra_label.configure(fg=p["fg_dim"])
        self.source_label.configure(fg=p["fg_faint"])
        self._apply_native_effects()
        self._render()

    @staticmethod
    def _all_descendants(widget):
        for child in widget.winfo_children():
            yield child
            yield from BalanceWatcher._all_descendants(child)

    def _toggle_topmost(self, var: tk.BooleanVar) -> None:
        value = bool(var.get())
        self.cfg["always_on_top"] = value
        try:
            self.root.attributes("-topmost", value)
        except Exception:
            pass
        config_mod.save(self.cfg)

    # -------------------------------------------------------------- 开机自启
    @staticmethod
    def _startup_shortcut() -> str:
        appdata = os.environ.get("APPDATA", "")
        return os.path.join(
            appdata, "Microsoft", "Windows", "Start Menu", "Programs", "Startup", "API余额监控.lnk"
        )

    def _autostart_enabled(self) -> bool:
        return os.path.isfile(self._startup_shortcut())

    @staticmethod
    def _launch_target() -> Tuple[str, str]:
        """返回 (可执行文件, 参数)；打包成 exe 后不需要再带脚本路径。"""
        if getattr(sys, "frozen", False):
            return sys.executable, ""
        script = os.path.join(config_mod.ROOT_DIR, "main.pyw")
        if not os.path.isfile(script):
            script = os.path.join(config_mod.ROOT_DIR, "main.py")
        pythonw = os.path.join(os.path.dirname(sys.executable), "pythonw.exe")
        exe = pythonw if os.path.isfile(pythonw) else sys.executable
        return exe, '"%s"' % script

    def _toggle_autostart(self, var: tk.BooleanVar) -> None:
        shortcut = self._startup_shortcut()
        try:
            if var.get():
                exe, args = self._launch_target()
                self._create_shortcut(shortcut, exe, args)
                note = "已加入开机自启"
            else:
                if os.path.isfile(shortcut):
                    os.remove(shortcut)
                note = "已取消开机自启"
        except Exception as exc:
            messagebox.showerror("开机自启", "设置失败：%s" % exc, parent=self.root)
            var.set(self._autostart_enabled())
            return
        self._flash_status(note)

    @staticmethod
    def _create_shortcut(path: str, target: str, arguments: str) -> None:
        os.makedirs(os.path.dirname(path), exist_ok=True)
        workdir = config_mod.ROOT_DIR
        script = (
            "$s=(New-Object -ComObject WScript.Shell).CreateShortcut('%s');"
            "$s.TargetPath='%s';$s.Arguments='%s';$s.WorkingDirectory='%s';"
            "$s.WindowStyle=7;$s.Description='API 余额监控';$s.Save()"
        ) % (path, target, arguments, workdir)
        subprocess.run(
            ["powershell", "-NoProfile", "-NonInteractive", "-Command", script],
            check=True,
            creationflags=getattr(subprocess, "CREATE_NO_WINDOW", 0),
            capture_output=True,
        )

    # -------------------------------------------------------------- 悬停提示
    def _on_enter(self, _event) -> None:
        self._destroy_tooltip()
        self._tooltip_timer = self.root.after(TOOLTIP_DELAY_MS, self._show_tooltip)

    def _on_leave(self, _event) -> None:
        self._destroy_tooltip()

    def _destroy_tooltip(self) -> None:
        if self._tooltip_timer:
            try:
                self.root.after_cancel(self._tooltip_timer)
            except Exception:
                pass
            self._tooltip_timer = None
        if self._tooltip is not None:
            try:
                self._tooltip.destroy()
            except Exception:
                pass
            self._tooltip = None

    def _show_tooltip(self) -> None:
        self._tooltip_timer = None
        text = self._tooltip_text()
        if not text:
            return
        p = self.palette
        tip = tk.Toplevel(self.root)
        tip.overrideredirect(True)
        tip.attributes("-topmost", True)
        try:
            tip.attributes("-alpha", 0.97)
        except Exception:
            pass
        frame = tk.Frame(tip, bg=p["border"])
        frame.pack(fill="both", expand=True)
        tk.Label(
            frame,
            text=text,
            font=self.f_tiny,
            bg=p["bg_soft"],
            fg=p["fg"],
            justify="left",
            anchor="w",
            padx=8,
            pady=6,
        ).pack(padx=1, pady=1)
        tip.update_idletasks()
        area = winapi.work_area(self.root)
        y = self.root.winfo_y() + self.root.winfo_height() + 4
        if y + tip.winfo_reqheight() > area[3]:
            y = self.root.winfo_y() - tip.winfo_reqheight() - 4
        tip.geometry("+%d+%d" % (self.root.winfo_x(), y))
        self._tooltip = tip

    def _host(self) -> str:
        return str(self.cfg["base_url"]).split("//")[-1].split("/")[0]

    def _tooltip_text(self) -> str:
        lines: List[str] = []
        if self.last_ok is not None:
            for info in self.last_ok.balances:
                detail = info.breakdown()
                line = "%s 余额 %s" % (info.currency, info.amount_text())
                if detail:
                    line += "   (%s)" % detail
                lines.append(line)
            lines.append("更新于 %s" % _human_ago(time.time() - self.last_ok_at))
        elif self.result is not None and not self.result.ok:
            lines.append(self.result.error_message)
        else:
            lines.append("正在获取余额…")
        lines.append("接口 %s" % self._host())
        lines.append("右键菜单 · 双击折叠")
        return "\n".join(lines)

    # ------------------------------------------------------------------ 设置
    def open_settings(self) -> None:
        from .settings_ui import SettingsDialog

        def on_saved(new_cfg: Dict[str, Any]) -> None:
            previous_theme = self.cfg["theme"]
            self.cfg = config_mod.normalize(new_cfg)
            self.fail_streak = 0
            self.next_delay = float(self.cfg["refresh_seconds"])
            try:
                self.root.attributes("-alpha", float(self.cfg["opacity"]))
                self.root.attributes("-topmost", bool(self.cfg["always_on_top"]))
            except Exception:
                pass
            if self.cfg["theme"] != previous_theme:
                # self.cfg 已经是新值，必须 force，否则会被“值相同”短路掉
                self._set_theme(self.cfg["theme"], force=True)
            self.refresh_now()

        SettingsDialog(self.widget, self.cfg, on_saved, self.font_family)

    def _open_config_dir(self) -> None:
        path = config_mod.config_path()
        try:
            if os.path.isfile(path):
                subprocess.Popen(["explorer", "/select,", path])
            else:
                directory = os.path.dirname(path)
                os.makedirs(directory, exist_ok=True)
                os.startfile(directory)  # noqa: S606
        except Exception as exc:
            messagebox.showerror("打开目录", str(exc), parent=self.root)

    def _about(self) -> None:
        messagebox.showinfo(
            "关于",
            "API 余额监控 1.0\n\n"
            "监控 DeepSeek API 账户余额的桌面挂件。\n\n"
            "左键拖动 · 单击刷新 · 双击折叠 · 右键菜单\n\n"
            "配置文件：%s\n"
            "环境变量 DEEPSEEK_API_KEY / DEEPSEEK_BASE_URL 优先级高于配置文件。"
            % config_mod.config_path(),
            parent=self.root,
        )

    # ------------------------------------------------------------------ 刷新
    def refresh_now(self) -> None:
        if self.fetching:
            return
        self._cancel_fetch_timer()
        self.fetching = True
        self.status_label.configure(text="同步中…", fg=self.palette["accent"])
        threading.Thread(target=self._fetch_worker, daemon=True).start()

    def _fetch_worker(self) -> None:
        try:
            result = fetch_balance(self.cfg["api_key"], self.cfg["base_url"], float(self.cfg["timeout_seconds"]))
        except Exception as exc:  # 客户端已兜底，这里是最后一道保险
            result = BalanceResult(ok=False, error_kind="network", error_detail=str(exc))
        # 只入队，不碰任何 Tk 对象：跨线程调用 after() 会抛 "main thread is not in main loop"
        self._results.put(result)

    def _drain_results(self) -> None:
        while True:
            try:
                result = self._results.get_nowait()
            except queue.Empty:
                return
            self._apply_result(result)

    def _apply_result(self, result: BalanceResult) -> None:
        self.fetching = False
        self.result = result
        if result.ok:
            self.last_ok = result
            self.last_ok_at = time.time()
            self.fail_streak = 0
            self.next_delay = float(self.cfg["refresh_seconds"])
        else:
            self.fail_streak += 1
            self.next_delay = self._next_delay_for(self.fail_streak)
        self._render()
        self._schedule(self.next_delay)

    @staticmethod
    def _next_delay_for(fail_streak: int) -> float:
        """连续失败时按阶梯退避，避免把接口打成限流。"""
        index = max(0, min(int(fail_streak) - 1, len(BACKOFF_STEPS) - 1))
        return float(BACKOFF_STEPS[index])

    def _render(self) -> None:
        p = self.palette
        info = self.last_ok.primary() if self.last_ok is not None else None
        fresh = bool(self.result is not None and self.result.ok)

        amount = "--"
        color = p["fg_faint"]
        status = "等待首次同步"
        status_fg = p["fg_faint"]
        source = ""
        extra_lines: List[str] = []

        if info is not None:
            level = theme_mod.status_level(
                info.total, float(self.cfg["low_threshold"]), float(self.cfg["critical_threshold"])
            )
            amount = info.amount_text()
            color = p[STATE_COLORS[level]]
            for other in (self.last_ok.others() if self.last_ok else []):
                extra_lines.append("另 %s %s" % (other.amount_text(), other.currency))
            if fresh:
                status = _human_ago(time.time() - self.last_ok_at)
                if self.last_ok.is_available is False:
                    status = "余额不足 · 接口停用"
                    color = p["danger"]
                elif level == "low":
                    status += " · 偏低"
                elif level in ("critical", "depleted"):
                    status += " · 告急"
                status_fg = p["fg_faint"]
                source = self._host()
            else:
                status = "离线 · 上次数据"
                status_fg = p["danger"] if level in ("critical", "depleted") else p["warn"]
                source = _human_ago(time.time() - self.last_ok_at)
        elif self.result is not None and not self.result.ok:
            status = self.result.error_message
            status_fg = p["danger"]
            if self.next_delay > float(self.cfg["refresh_seconds"]):
                status += " · %s" % _human_countdown(self.next_delay)

        self.dot.configure(fg=color)
        self.dot_small.configure(fg=color)
        self.amount_label.configure(text=amount, fg=color if info is not None else p["fg_faint"])
        self.amount_small.configure(text=amount, fg=color if info is not None else p["fg_faint"])
        self.status_label.configure(text=status, fg=status_fg)

        if not self._collapsed_ui:
            text = "\n".join(extra_lines)
            if text != self.extra_label.cget("text"):
                self.extra_label.configure(text=text)
            if extra_lines and not self._extra_visible:
                self.extra_label.pack(fill="x", pady=(1, 0))
                self._extra_visible = True
            elif not extra_lines and self._extra_visible:
                self.extra_label.pack_forget()
                self._extra_visible = False
            self.source_label.configure(text=source)

        # 行数变化会改变内容高度，这里补一次自适应（内部有重入保护）
        self._resize_if_height_changed()
    def _flash_status(self, text: str) -> None:
        self.status_label.configure(text=text, fg=self.palette["accent"])
        self.root.after(2500, self._render)

    # ------------------------------------------------------------------ 定时
    def _schedule(self, delay: float) -> None:
        self._cancel_fetch_timer()
        self._fetch_timer = self.root.after(max(5, int(delay * 1000)), self.refresh_now)

    def _cancel_fetch_timer(self) -> None:
        if self._fetch_timer:
            try:
                self.root.after_cancel(self._fetch_timer)
            except Exception:
                pass
            self._fetch_timer = None

    def _tick(self) -> None:
        """每秒心跳：刷新“多久之前”文案与重试倒计时。"""
        self._tick_timer = self.root.after(1000, self._tick)
        if not self.fetching:
            self._render()

    def _poll_results(self) -> None:
        """高频轻量心跳：尽快把后台结果搬回界面（跨线程只能经由队列）。"""
        self._poll_timer = self.root.after(200, self._poll_results)
        self._drain_results()

    def quit(self) -> None:
        self._destroy_tooltip()
        for timer in (self._fetch_timer, self._tick_timer, self._poll_timer):
            if timer:
                try:
                    self.root.after_cancel(timer)
                except Exception:
                    pass
        self._fetch_timer = None
        self._tick_timer = None
        self._poll_timer = None
        try:
            self.cfg["window_x"] = self.root.winfo_x()
            self.cfg["window_y"] = self.root.winfo_y()
            config_mod.save(self.cfg)
        except Exception:
            pass
        try:
            self.root.destroy()
        except Exception:
            pass

    def run(self) -> None:
        self._dump_geometry_if_requested()
        self.refresh_now()
        self.root.mainloop()

    def _dump_geometry_if_requested(self) -> None:
        """APIBALANCE_GEOMETRY=<path> 时把首帧几何/缩放写出去，供启动链路验证核对。"""
        target = os.environ.get("APIBALANCE_GEOMETRY", "").strip()
        if not target:
            return
        try:
            import json

            self.root.update_idletasks()
            payload = {
                "tk_scaling": float(self.root.tk.call("tk", "scaling")),
                "logical_width": self.root.winfo_width(),
                "logical_height": self.root.winfo_height(),
                "requested_height": self.body.winfo_reqheight(),
                "screen_width": self.root.winfo_screenwidth(),
                "screen_height": self.root.winfo_screenheight(),
                "font_amount": list(self.f_amount),
                "geometry": self.root.geometry(),
            }
            with open(target, "w", encoding="utf-8") as fh:
                json.dump(payload, fh, ensure_ascii=False, indent=2)
        except Exception as exc:  # 仅诊断用途，失败不影响运行
            print("[geometry] 写出失败: %s" % exc)


def run(cfg: Optional[Dict[str, Any]] = None) -> None:
    BalanceWatcher(cfg if cfg is not None else config_mod.load()).run()
