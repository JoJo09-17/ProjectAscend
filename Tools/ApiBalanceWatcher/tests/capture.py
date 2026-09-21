# -*- coding: utf-8 -*-
"""测试用：无第三方依赖的窗口截图（ctypes + zlib 手写 PNG）。

仅用于开发期验证渲染，不属于运行时依赖。
"""

from __future__ import annotations

import ctypes
import ctypes.wintypes as wintypes
import struct
import zlib

SRCCOPY = 0x00CC0020
DIB_RGB_COLORS = 0
BI_RGB = 0


class BITMAPINFOHEADER(ctypes.Structure):
    _fields_ = [
        ("biSize", wintypes.DWORD),
        ("biWidth", wintypes.LONG),
        ("biHeight", wintypes.LONG),
        ("biPlanes", wintypes.WORD),
        ("biBitCount", wintypes.WORD),
        ("biCompression", wintypes.DWORD),
        ("biSizeImage", wintypes.DWORD),
        ("biXPelsPerMeter", wintypes.LONG),
        ("biYPelsPerMeter", wintypes.LONG),
        ("biClrUsed", wintypes.DWORD),
        ("biClrImportant", wintypes.DWORD),
    ]


class BITMAPINFO(ctypes.Structure):
    _fields_ = [("bmiHeader", BITMAPINFOHEADER), ("bmiColors", wintypes.DWORD * 3)]


def _write_png(path: str, width: int, height: int, rgb_rows) -> None:
    raw = bytearray()
    for row in rgb_rows:
        raw.append(0)
        raw.extend(row)

    def chunk(tag: bytes, data: bytes) -> bytes:
        return (
            struct.pack(">I", len(data))
            + tag
            + data
            + struct.pack(">I", zlib.crc32(tag + data) & 0xFFFFFFFF)
        )

    header = struct.pack(">IIBBBBB", width, height, 8, 2, 0, 0, 0)
    png = (
        b"\x89PNG\r\n\x1a\n"
        + chunk(b"IHDR", header)
        + chunk(b"IDAT", zlib.compress(bytes(raw), 6))
        + chunk(b"IEND", b"")
    )
    with open(path, "wb") as fh:
        fh.write(png)


def _hwnd_of(title: str = None, hwnd: int = None) -> int:
    """优先用 hwnd；否则按标题找可见顶层窗口。"""
    if hwnd:
        return int(hwnd)
    user32 = ctypes.windll.user32
    found = []

    @ctypes.WINFUNCTYPE(wintypes.BOOL, wintypes.HWND, wintypes.LPARAM)
    def callback(h, _lparam):
        length = user32.GetWindowTextLengthW(h)
        if length:
            buffer = ctypes.create_unicode_buffer(length + 1)
            user32.GetWindowTextW(h, buffer, length + 1)
            if buffer.value == title and user32.IsWindowVisible(h):
                found.append(h)
        return True

    user32.EnumWindows(callback, 0)
    return int(found[0]) if found else 0


def capture_window(path: str, title: str = None, hwnd: int = None) -> str:
    """把窗口像素写成 PNG。先试 PrintWindow，失败则从屏幕 BitBlt。"""
    user32 = ctypes.windll.user32
    gdi32 = ctypes.windll.gdi32

    handle = _hwnd_of(title, hwnd)
    if not handle:
        raise RuntimeError("找不到窗口: title=%r hwnd=%r" % (title, hwnd))

    rect = wintypes.RECT()
    if not user32.GetWindowRect(handle, ctypes.byref(rect)):
        raise RuntimeError("GetWindowRect 失败")
    width = rect.right - rect.left
    height = rect.bottom - rect.top
    if width <= 0 or height <= 0:
        raise RuntimeError("窗口尺寸异常: %dx%d" % (width, height))

    window_dc = user32.GetWindowDC(handle)
    mem_dc = gdi32.CreateCompatibleDC(window_dc)
    bitmap = gdi32.CreateCompatibleBitmap(window_dc, width, height)
    gdi32.SelectObject(mem_dc, bitmap)
    try:
        # 0x00000002 = PW_RENDERFULLCONTENT，抓得到无边框/圆角窗口内容
        ok = user32.PrintWindow(handle, mem_dc, 2)
        if not ok:
            gdi32.BitBlt(mem_dc, 0, 0, width, height, window_dc, 0, 0, SRCCOPY)

        info = BITMAPINFO()
        info.bmiHeader.biSize = ctypes.sizeof(BITMAPINFOHEADER)
        info.bmiHeader.biWidth = width
        info.bmiHeader.biHeight = -height  # 负值 = 自上而下
        info.bmiHeader.biPlanes = 1
        info.bmiHeader.biBitCount = 32
        info.bmiHeader.biCompression = BI_RGB

        buffer_size = width * height * 4
        buffer = ctypes.create_string_buffer(buffer_size)
        if not gdi32.GetDIBits(mem_dc, bitmap, 0, height, buffer, ctypes.byref(info), DIB_RGB_COLORS):
            raise RuntimeError("GetDIBits 失败")

        data = buffer.raw
        rows = []
        for y in range(height):
            base = y * width * 4
            row = bytearray(width * 3)
            for x in range(width):
                row[x * 3] = data[base + x * 4 + 2]  # B -> R
                row[x * 3 + 1] = data[base + x * 4 + 1]  # G
                row[x * 3 + 2] = data[base + x * 4]  # R -> B
            rows.append(bytes(row))
    finally:
        gdi32.DeleteObject(bitmap)
        gdi32.DeleteDC(mem_dc)
        user32.ReleaseDC(handle, window_dc)

    _write_png(path, width, height, rows)
    return path


if __name__ == "__main__":
    import sys

    target = sys.argv[1] if len(sys.argv) > 1 else "API 余额"
    out = sys.argv[2] if len(sys.argv) > 2 else "window.png"
    print(capture_window(out, title=target))
