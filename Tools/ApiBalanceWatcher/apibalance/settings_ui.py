# -*- coding: utf-8 -*-
"""设置对话框。自定义标题栏，跟挂件同一套配色。"""

from __future__ import annotations

import os
import threading
import tkinter as tk
from tkinter import ttk
from typing import Any, Callable, Dict, Optional

from . import config as config_mod
from . import theme as theme_mod
from . import winapi
from .client import fetch_balance

DIALOG_WIDTH = 434
INTERVAL_CHOICES = (
    ("15 秒", 15),
    ("30 秒", 30),
    ("1 分钟", 60),
    ("5 分钟", 300),
    ("15 分钟", 900),
    ("1 小时", 3600),
)
THEME_CHOICES = (("深色", "dark"), ("午夜", "midnight"), ("浅色", "light"))
MASK_CHAR = "●"
STARTUP_SHORTCUT_NAME = "API余额监控.lnk"


def startup_shortcut_path() -> str:
    appdata = os.environ.get("APPDATA", "")
    return os.path.join(appdata, "Microsoft", "Windows", "Start Menu", "Programs", "Startup", STARTUP_SHORTCUT_NAME)


class SettingsDialog:
    """模态设置窗。

    owner 需要是挂件本身（BalanceWatcher 兼容 tk.Misc）：界面配色取自它，
    主题/透明度/开机自启的副作用也回灌给它，保证保存后立即生效。
    """

    def __init__(
        self,
        owner: Any,
        cfg: Dict[str, Any],
        on_saved: Callable[[Dict[str, Any]], None],
        font_family: str,
    ) -> None:
        self.owner = owner  # 挂件代理：用于 attributes()/winfo_* 与 _toggle_autostart
        self.parent = owner.tk if hasattr(owner, "tk") else owner  # 真正的 Tk 窗口
        self.original = dict(cfg)
        self.cfg = dict(cfg)
        self.on_saved = on_saved
        self.font_family = font_family
        self.palette = theme_mod.palette(cfg["theme"])
        self.testing = False
        self._drag = {"x": 0, "y": 0, "cx": 0, "cy": 0}
        self._original_alpha: Optional[float] = None
        try:
            self._original_alpha = float(self.parent.attributes("-alpha"))
        except Exception:
            pass

        self.win = tk.Toplevel(self.parent)
        self.win.withdraw()
        self.win.title("API 余额监控 · 设置")
        self.win.configure(bg=self.palette["border"])
        try:
            self.win.transient(self.parent)
        except Exception:
            pass

        self._build_all()
        self._position()
        self.win.deiconify()
        self.win.attributes("-topmost", True)
        self.win.update_idletasks()
        self._apply_native_effects()
        try:
            self.win.grab_set()
        except Exception:
            pass
        self.win.bind("<Escape>", lambda _e: self.cancel())
        self.win.bind("<Control-s>", lambda _e: self.save())
        self.win.protocol("WM_DELETE_WINDOW", self.cancel)
        self.key_entry.focus_set()

        # 挂到窗口上，便于外部（含冒烟测试）拿到控件做端到端校验
        self.win.settings = self

    # ------------------------------------------------------------ 字体/控件
    def _font(self, spec, bold: bool = False):
        size, _style = spec
        return (self.font_family, size, "bold") if bold else (self.font_family, size)

    def _build_all(self) -> None:
        p = self.palette
        self.f_title = self._font(theme_mod.FONT_TITLE, bold=True)
        self.f_body = self._font(theme_mod.FONT_TITLE)
        self.f_small = self._font(theme_mod.FONT_SMALL)

        outer = tk.Frame(self.win, bg=p["border"])
        outer.pack(fill="both", expand=True, padx=1, pady=1)
        body = tk.Frame(outer, bg=p["bg"])
        body.pack(fill="both", expand=True)

        bar = tk.Frame(body, bg=p["bg"])
        bar.pack(fill="x", padx=12, pady=(9, 5))
        title = tk.Label(bar, text="设置", font=self.f_title, bg=p["bg"], fg=p["fg"])
        title.pack(side="left")
        close = tk.Label(bar, text="✕", font=self.f_small, bg=p["bg"], fg=p["fg_faint"], cursor="hand2")
        close.pack(side="right")
        close.bind("<Button-1>", lambda _e: self.cancel())
        close.bind("<Enter>", lambda _e: close.configure(fg=p["danger"]))
        close.bind("<Leave>", lambda _e: close.configure(fg=p["fg_faint"]))
        for widget in (bar, title):
            widget.bind("<Button-1>", self._on_press)
            widget.bind("<B1-Motion>", self._on_drag)

        tk.Frame(body, bg=p["border"], height=1).pack(fill="x", padx=12)

        content = tk.Frame(body, bg=p["bg"])
        content.pack(fill="both", expand=True, padx=14, pady=(4, 6))

        self._build_key_section(content)
        self._build_refresh_section(content)
        self._build_appearance_section(content)
        self._build_footer(body)

    def _build_key_section(self, content) -> None:
        p = self.palette
        self._section(content, "API Key")
        self.key_var = tk.StringVar(value=self.cfg["api_key"])
        row = tk.Frame(content, bg=p["bg"])
        row.pack(fill="x", pady=(0, 2))
        self.key_entry = tk.Entry(
            row,
            textvariable=self.key_var,
            show=MASK_CHAR,
            font=self.f_body,
            bg=p["bg_soft"],
            fg=p["fg"],
            insertbackground=p["fg"],
            relief="flat",
            highlightthickness=1,
            highlightbackground=p["border"],
            highlightcolor=p["accent"],
        )
        self.key_entry.pack(side="left", fill="x", expand=True, ipady=4, padx=(0, 8))
        self.show_var = tk.BooleanVar(master=self.win, value=False)
        self._check(row, "显示", self.show_var, self._toggle_show).pack(side="left")

        tk.Label(
            content,
            text="platform.deepseek.com → API keys 里创建；环境变量 DEEPSEEK_API_KEY 优先级更高。",
            font=self.f_small,
            bg=p["bg"],
            fg=p["fg_faint"],
            anchor="w",
            justify="left",
            wraplength=DIALOG_WIDTH - 40,
        ).pack(fill="x")

        actions = tk.Frame(content, bg=p["bg"])
        actions.pack(fill="x", pady=(6, 2))
        self.test_label = tk.Label(actions, text="", font=self.f_small, bg=p["bg"], fg=p["fg_dim"], anchor="w")
        self.test_label.pack(side="left", fill="x", expand=True)
        self._button(actions, "测试连接", self.test_connection, primary=False).pack(side="right")

    def _build_refresh_section(self, content) -> None:
        self._section(content, "刷新与告警")
        grid = tk.Frame(content, bg=self.palette["bg"])
        grid.pack(fill="x")
        grid.columnconfigure(1, weight=1)

        self._row_label(grid, 0, "刷新间隔")
        self.interval_var = tk.StringVar(master=self.win, value=self._interval_label(self.cfg["refresh_seconds"]))
        ttk.Combobox(
            grid,
            textvariable=self.interval_var,
            values=[label for label, _ in INTERVAL_CHOICES],
            state="readonly",
            font=self.f_body,
            width=10,
        ).grid(row=0, column=1, sticky="ew", pady=2)

        self._row_label(grid, 1, "低余额提醒")
        self.low_var = tk.StringVar(master=self.win, value="%g" % float(self.cfg["low_threshold"]))
        self._entry(grid, self.low_var).grid(row=1, column=1, sticky="ew", pady=2)

        self._row_label(grid, 2, "严重告急")
        self.critical_var = tk.StringVar(master=self.win, value="%g" % float(self.cfg["critical_threshold"]))
        self._entry(grid, self.critical_var).grid(row=2, column=1, sticky="ew", pady=2)

    def _build_appearance_section(self, content) -> None:
        p = self.palette
        self._section(content, "外观与行为")
        grid = tk.Frame(content, bg=p["bg"])
        grid.pack(fill="x")
        grid.columnconfigure(1, weight=1)

        self._row_label(grid, 0, "主题")
        self.theme_var = tk.StringVar(
            master=self.win, value={v: k for k, v in THEME_CHOICES}[self.cfg["theme"]]
        )
        combo = ttk.Combobox(
            grid,
            textvariable=self.theme_var,
            values=[label for label, _ in THEME_CHOICES],
            state="readonly",
            font=self.f_body,
            width=10,
        )
        combo.grid(row=0, column=1, sticky="ew", pady=2)
        combo.bind("<<ComboboxSelected>>", lambda _e: self._on_theme_change())

        self._row_label(grid, 1, "不透明度")
        opac_row = tk.Frame(grid, bg=p["bg"])
        opac_row.grid(row=1, column=1, sticky="ew", pady=2)
        self.opacity_var = tk.DoubleVar(master=self.win, value=float(self.cfg["opacity"]) * 100.0)
        self.opacity_label = tk.Label(
            opac_row, text="%d%%" % int(self.opacity_var.get()), font=self.f_small, bg=p["bg"], fg=p["fg_dim"],
            width=5, anchor="e",
        )
        self.opacity_label.pack(side="right")
        tk.Scale(
            opac_row,
            from_=35,
            to=100,
            orient="horizontal",
            variable=self.opacity_var,
            command=self._on_opacity,
            showvalue=False,
            bg=p["bg"],
            fg=p["fg"],
            troughcolor=p["bg_soft"],
            activebackground=p["accent"],
            highlightthickness=0,
            bd=0,
            sliderrelief="flat",
            length=170,
        ).pack(side="left", fill="x", expand=True)

        flags = tk.Frame(grid, bg=p["bg"])
        flags.grid(row=2, column=0, columnspan=2, sticky="w", pady=(5, 0))
        self.topmost_var = tk.BooleanVar(master=self.win, value=bool(self.cfg["always_on_top"]))
        self._check(flags, "窗口置顶", self.topmost_var).pack(side="left", padx=(0, 14))
        self.collapsed_var = tk.BooleanVar(master=self.win, value=bool(self.cfg["start_collapsed"]))
        self._check(flags, "启动时折叠", self.collapsed_var).pack(side="left", padx=(0, 14))
        self.autostart_var = tk.BooleanVar(master=self.win, value=os.path.isfile(startup_shortcut_path()))
        self._check(flags, "开机自启", self.autostart_var).pack(side="left")

    def _build_footer(self, body) -> None:
        p = self.palette
        tk.Frame(body, bg=p["border"], height=1).pack(fill="x", padx=12)
        footer = tk.Frame(body, bg=p["bg"])
        footer.pack(fill="x", padx=14, pady=(8, 12))
        tk.Label(
            footer, text=config_mod.config_path(), font=self.f_small, bg=p["bg"], fg=p["fg_faint"], anchor="w"
        ).pack(side="left")
        self._button(footer, "保存", self.save, primary=True).pack(side="right")
        self._button(footer, "取消", self.cancel, primary=False).pack(side="right", padx=(0, 6))

    def _section(self, parent, text: str) -> None:
        p = self.palette
        row = tk.Frame(parent, bg=p["bg"])
        row.pack(fill="x", pady=(9, 4))
        tk.Label(
            row, text=text, font=self._font(theme_mod.FONT_SMALL, bold=True), bg=p["bg"], fg=p["accent"]
        ).pack(side="left")
        tk.Frame(row, bg=p["border"], height=1).pack(side="left", fill="x", expand=True, padx=(8, 0), pady=(6, 0))

    def _row_label(self, grid, row: int, text: str) -> None:
        tk.Label(
            grid, text=text, font=self.f_body, bg=self.palette["bg"], fg=self.palette["fg_dim"], anchor="w"
        ).grid(row=row, column=0, sticky="w", padx=(0, 10), pady=2)

    def _entry(self, parent, var: tk.StringVar) -> tk.Entry:
        p = self.palette
        return tk.Entry(
            parent,
            textvariable=var,
            font=self.f_body,
            bg=p["bg_soft"],
            fg=p["fg"],
            insertbackground=p["fg"],
            relief="flat",
            highlightthickness=1,
            highlightbackground=p["border"],
            highlightcolor=p["accent"],
            width=12,
        )

    def _check(self, parent, text: str, var: tk.BooleanVar, command=None) -> tk.Checkbutton:
        p = self.palette
        return tk.Checkbutton(
            parent,
            text=text,
            variable=var,
            command=command,
            font=self.f_body,
            bg=p["bg"],
            fg=p["fg"],
            activebackground=p["bg"],
            activeforeground=p["fg"],
            selectcolor=p["bg_soft"],
            highlightthickness=0,
            bd=0,
            cursor="hand2",
        )

    def _button(self, parent, text: str, command, primary: bool) -> tk.Label:
        p = self.palette
        bg = p["accent"] if primary else p["bg_soft"]
        fg = "#ffffff" if primary else p["fg"]
        hover = "#3d78e6" if primary else p["border"]
        label = tk.Label(parent, text=text, font=self.f_body, bg=bg, fg=fg, padx=14, pady=5, cursor="hand2")
        label.bind("<Enter>", lambda _e: label.configure(bg=hover))
        label.bind("<Leave>", lambda _e: label.configure(bg=bg))
        label.bind("<Button-1>", lambda _e: command())
        return label

    # ---------------------------------------------------------------- 窗口
    def _on_press(self, event) -> None:
        self._drag.update(x=event.x_root, y=event.y_root, cx=self.win.winfo_x(), cy=self.win.winfo_y())

    def _on_drag(self, event) -> None:
        self.win.geometry(
            "+%d+%d"
            % (
                self._drag["cx"] + event.x_root - self._drag["x"],
                self._drag["cy"] + event.y_root - self._drag["y"],
            )
        )

    def _position(self) -> None:
        self.win.update_idletasks()
        height = self.win.winfo_reqheight()
        try:
            px, py, pw = self.owner.winfo_x(), self.owner.winfo_y(), self.owner.winfo_width()
        except Exception:
            px, py, pw = 0, 0, 0
        area = winapi.work_area(self.win)
        x = px - DIALOG_WIDTH - 12
        if x < area[0] + 8:
            x = px + pw + 12
        x, y = winapi.clamp_to_work_area(int(x), int(py), DIALOG_WIDTH, height, area)
        self.win.geometry("%dx%d+%d+%d" % (DIALOG_WIDTH, height, x, y))

    def _apply_native_effects(self) -> None:
        try:
            winapi.apply_window_effects(self.win, self.cfg["theme"] != "light", 1.0)
            winapi.set_rounded_region(self.win, self.win.winfo_width(), self.win.winfo_height(), 12)
        except Exception:
            pass

    # ---------------------------------------------------------------- 交互
    def _toggle_show(self) -> None:
        self.key_entry.configure(show="" if self.show_var.get() else MASK_CHAR)

    def _on_theme_change(self) -> None:
        name = {label: value for label, value in THEME_CHOICES}[self.theme_var.get()]
        if name == self.cfg["theme"]:
            return
        # 重建界面最省事，也保证所有配色一次到位
        self.cfg["theme"] = name
        for child in list(self.win.winfo_children()):
            child.destroy()
        self.palette = theme_mod.palette(name)
        self.win.configure(bg=self.palette["border"])
        self._build_all()
        self.win.update_idletasks()
        self._apply_native_effects()

    def _on_opacity(self, _value=None) -> None:
        value = max(35.0, min(100.0, float(self.opacity_var.get()))) / 100.0
        self.opacity_label.configure(text="%d%%" % int(round(value * 100)))
        try:
            self.owner.attributes("-alpha", value)
        except Exception:
            pass

    def _collect(self) -> Dict[str, Any]:
        cfg = dict(self.cfg)
        cfg["api_key"] = self.key_var.get().strip()
        cfg["refresh_seconds"] = {label: value for label, value in INTERVAL_CHOICES}.get(
            self.interval_var.get(), cfg["refresh_seconds"]
        )
        cfg["low_threshold"] = self._parse_number(self.low_var.get(), cfg["low_threshold"])
        cfg["critical_threshold"] = self._parse_number(self.critical_var.get(), cfg["critical_threshold"])
        cfg["theme"] = {label: value for label, value in THEME_CHOICES}[self.theme_var.get()]
        cfg["opacity"] = max(0.35, min(1.0, float(self.opacity_var.get()) / 100.0))
        cfg["always_on_top"] = bool(self.topmost_var.get())
        cfg["start_collapsed"] = bool(self.collapsed_var.get())
        return config_mod.normalize(cfg)

    @staticmethod
    def _parse_number(text: str, fallback: float) -> float:
        try:
            return float(str(text).strip())
        except (TypeError, ValueError):
            return fallback

    @staticmethod
    def _interval_label(seconds: int) -> str:
        for label, value in INTERVAL_CHOICES:
            if value == int(seconds):
                return label
        return "%d 秒" % int(seconds)

    # ------------------------------------------------------------ 测试连接
    def test_connection(self) -> None:
        if self.testing:
            return
        key = self.key_var.get().strip()
        if not key:
            self._set_test_text("请先填写 API Key", self.palette["warn"])
            return
        self.testing = True
        self._set_test_text("正在测试…", self.palette["accent"])
        threading.Thread(
            target=self._test_worker,
            args=(key, self.cfg["base_url"], float(self.cfg["timeout_seconds"])),
            daemon=True,
        ).start()

    def _test_worker(self, key: str, base_url: str, timeout: float) -> None:
        result = fetch_balance(key, base_url, timeout)
        try:
            self.win.after(0, lambda: self._apply_test(result))
        except Exception:
            pass

    def _apply_test(self, result) -> None:
        self.testing = False
        if not result.ok:
            self._set_test_text(result.error_message, self.palette["danger"])
            return
        info = result.primary()
        if info is None:
            self._set_test_text("连接成功", self.palette["ok"])
            return
        if result.is_available is False:
            self._set_test_text("连接成功，但余额不足：%s" % info.amount_text(), self.palette["danger"])
        else:
            self._set_test_text("连接成功，余额 %s" % info.amount_text(), self.palette["ok"])

    def _set_test_text(self, text: str, color: str) -> None:
        try:
            self.test_label.configure(text=text, fg=color)
        except tk.TclError:
            pass

    # ---------------------------------------------------------------- 收尾
    def save(self) -> None:
        new_cfg = self._collect()
        try:
            config_mod.save(new_cfg)
        except Exception as exc:
            self._set_test_text("保存失败：%s" % exc, self.palette["danger"])
            return
        try:
            self._sync_autostart(bool(self.autostart_var.get()))
        except Exception as exc:
            self._set_test_text("自启设置失败：%s" % exc, self.palette["warn"])
        self._close(restore_alpha=False)
        self.on_saved(new_cfg)

    def _sync_autostart(self, enabled: bool) -> None:
        """开机自启的副作用统一交给挂件处理，避免两处实现漂移。"""
        setter = getattr(self.owner, "_toggle_autostart", None)
        if setter is None:
            return
        exists = os.path.isfile(startup_shortcut_path())
        if enabled == exists:
            return
        setter(tk.BooleanVar(master=self.win, value=enabled))

    def cancel(self) -> None:
        self._close(restore_alpha=True)

    def _close(self, restore_alpha: bool) -> None:
        if restore_alpha and self._original_alpha is not None:
            try:
                self.owner.attributes("-alpha", self._original_alpha)
            except Exception:
                pass
        try:
            self.win.grab_release()
        except Exception:
            pass
        try:
            self.win.destroy()
        except Exception:
            pass
