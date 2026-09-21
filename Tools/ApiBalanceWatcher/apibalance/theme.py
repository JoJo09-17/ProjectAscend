# -*- coding: utf-8 -*-
"""配色与字体。三种主题，都是纯色 + 一个状态色，保证小窗上可读。"""

from __future__ import annotations

from typing import Dict

THEMES: Dict[str, Dict[str, str]] = {
    "dark": {
        "bg": "#1b1d23",
        "bg_soft": "#24262e",
        "border": "#31343d",
        "fg": "#eceef2",
        "fg_dim": "#8b909c",
        "fg_faint": "#5d626d",
        "accent": "#4f8cff",
        "ok": "#3fd07d",
        "warn": "#f2c14e",
        "danger": "#ff5f6b",
    },
    "midnight": {
        "bg": "#0d1017",
        "bg_soft": "#141924",
        "border": "#1e2634",
        "fg": "#e8edf7",
        "fg_dim": "#79839a",
        "fg_faint": "#4c5568",
        "accent": "#5aa9ff",
        "ok": "#2ee6a8",
        "warn": "#ffc857",
        "danger": "#ff6b81",
    },
    "light": {
        "bg": "#f7f8fa",
        "bg_soft": "#ffffff",
        "border": "#dfe2e8",
        "fg": "#1d2027",
        "fg_dim": "#6b7280",
        "fg_faint": "#9aa0aa",
        "accent": "#2563eb",
        "ok": "#0f9d58",
        "warn": "#b7791f",
        "danger": "#d93025",
    },
}

FONT_FAMILY_CANDIDATES = ("Microsoft YaHei UI", "Microsoft YaHei", "Segoe UI", "Tahoma")

# 逻辑尺寸（缩放交给 Tk 的 DPI 处理）
FONT_TITLE = (9, "normal")
FONT_AMOUNT = (21, "bold")
FONT_SMALL = (8, "normal")
FONT_TINY = (7, "normal")


def palette(theme: str) -> Dict[str, str]:
    return THEMES.get(theme, THEMES["dark"])


def pick_font_family(root) -> str:
    """挑一个系统里真实存在的字体，避免 Tk 静默回退成难看的默认字体。"""
    try:
        import tkinter.font as tkfont

        available = {name.lower() for name in tkfont.families(root)}
    except Exception:
        return FONT_FAMILY_CANDIDATES[0]
    for candidate in FONT_FAMILY_CANDIDATES:
        if candidate.lower() in available:
            return candidate
    return FONT_FAMILY_CANDIDATES[-1]


def status_level(total: float, low: float, critical: float) -> str:
    """余额分档：normal / low / critical / depleted。"""
    if total <= 0:
        return "depleted"
    if total <= critical:
        return "critical"
    if total <= low:
        return "low"
    return "normal"
