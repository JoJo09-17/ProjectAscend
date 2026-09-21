# -*- coding: utf-8 -*-
"""Windows 原生小工具：DPI 感知、无边框窗口的圆角/模糊、工作区尺寸。

所有调用都做了兜底，非 Windows 或 API 不可用时全部退化为无操作。
"""

from __future__ import annotations

import ctypes
import sys
from typing import Optional, Tuple

IS_WINDOWS = sys.platform.startswith("win")

# --- DPI / per-monitor v2 -------------------------------------------------
try:  # pragma: no cover - 平台相关
    ctypes.windll.shcore.SetProcessDpiAwareness(2)
except Exception:
    try:
        ctypes.windll.user32.SetProcessDPIAware()
    except Exception:
        pass


def _try(func_name: str, *args) -> bool:
    if not IS_WINDOWS:
        return False
    try:
        return bool(getattr(ctypes.windll.dwmapi, func_name)(*args) == 0)
    except Exception:
        return False


def apply_window_effects(tk_window, dark: bool, opacity: float) -> None:
    """给无边框窗口加 Win11 圆角 + 可选亚克力模糊，并设置整体透明度。"""
    if not IS_WINDOWS:
        try:
            tk_window.attributes("-alpha", opacity)
        except Exception:
            pass
        return

    try:
        tk_window.update_idletasks()
        hwnd = ctypes.windll.user32.GetParent(tk_window.winfo_id()) or tk_window.winfo_id()
    except Exception:
        hwnd = None

    try:
        tk_window.attributes("-alpha", opacity)
    except Exception:
        pass

    if not hwnd:
        return

    # DWMWA_USE_IMMERSIVE_DARK_MODE：Win10 1809 用 19，更早的 build 用 20
    value = ctypes.c_int(1 if dark else 0)
    if not _try("DwmSetWindowAttribute", hwnd, 20, ctypes.byref(value), ctypes.sizeof(value)):
        _try("DwmSetWindowAttribute", hwnd, 19, ctypes.byref(value), ctypes.sizeof(value))

    # DWMWA_WINDOW_CORNER_PREFERENCE = 33, DWMWCP_ROUND = 2（Win11 才生效）
    corner = ctypes.c_int(2)
    _try("DwmSetWindowAttribute", hwnd, 33, ctypes.byref(corner), ctypes.sizeof(corner))


def set_rounded_region(tk_window, width: int, height: int, radius: int) -> None:
    """给无边框窗口裁一个圆角矩形区域（Win10 上也能有圆角）。

    SetWindowRgn 之后系统接管该 region 的所有权，不能再删除，因此这里不调用 DeleteObject。
    """
    if not IS_WINDOWS:
        return
    try:
        rgn = ctypes.windll.gdi32.CreateRoundRectRgn(0, 0, width + 1, height + 1, radius * 2, radius * 2)
        if not rgn:
            return
        hwnd = ctypes.windll.user32.GetParent(tk_window.winfo_id()) or tk_window.winfo_id()
        if not ctypes.windll.user32.SetWindowRgn(hwnd, rgn, True):
            ctypes.windll.gdi32.DeleteObject(rgn)
    except Exception:
        pass


def work_area(tk_window) -> Tuple[int, int, int, int]:
    """返回主显示器工作区 (left, top, right, bottom)，已排除任务栏。"""
    if IS_WINDOWS:
        try:
            rect = ctypes.wintypes.RECT()
            spi = 0x0030  # SPI_GETWORKAREA
            if ctypes.windll.user32.SystemParametersInfoW(spi, 0, ctypes.byref(rect), 0):
                return rect.left, rect.top, rect.right, rect.bottom
        except Exception:
            pass
    return 0, 0, tk_window.winfo_screenwidth(), tk_window.winfo_screenheight()


def clamp_to_work_area(x: int, y: int, width: int, height: int, area: Tuple[int, int, int, int]) -> Tuple[int, int]:
    left, top, right, bottom = area
    x = max(left, min(x, right - width))
    y = max(top, min(y, bottom - height))
    return int(x), int(y)


# ctypes.wintypes 需要显式导入才会挂到 ctypes 上
if IS_WINDOWS:  # pragma: no cover
    import ctypes.wintypes  # noqa: E402,F401
