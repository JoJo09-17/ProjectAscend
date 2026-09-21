# -*- coding: utf-8 -*-
"""配置加载与持久化。

优先级（从高到低）：
    1. 环境变量（DEEPSEEK_API_KEY / DEEPSEEK_BASE_URL / APIBALANCE_CONFIG）
    2. 配置文件 settings.json（与本包同级目录或用户指定路径）
    3. 代码内 DEFAULTS

配置文件里保存的是明文 API Key，仅存本机，.gitignore 已排除。
"""

from __future__ import annotations

import json
import os
import tempfile
from typing import Any, Dict

PKG_DIR = os.path.dirname(os.path.abspath(__file__))
ROOT_DIR = os.path.dirname(PKG_DIR)

DEFAULTS: Dict[str, Any] = {
    "api_key": "",
    "base_url": "https://api.deepseek.com",
    "refresh_seconds": 60,
    "timeout_seconds": 15,
    "low_threshold": 10.0,
    "critical_threshold": 3.0,
    "opacity": 0.94,
    "theme": "dark",
    "always_on_top": True,
    "start_collapsed": False,
    "show_quit_button": True,
    "window_x": None,
    "window_y": None,
}

# 反代 / 自建网关的用户改这两个环境变量即可，不必动代码
ENV_API_KEY = "DEEPSEEK_API_KEY"
ENV_BASE_URL = "DEEPSEEK_BASE_URL"
ENV_CONFIG_PATH = "APIBALANCE_CONFIG"


def config_path() -> str:
    override = os.environ.get(ENV_CONFIG_PATH, "").strip()
    if override:
        return os.path.abspath(os.path.expandvars(os.path.expanduser(override)))
    return os.path.join(ROOT_DIR, "settings.json")


def _coerce(key: str, value: Any, default: Any) -> Any:
    """按默认值类型做一次宽松转换，避免手改配置写错类型导致崩溃。"""
    try:
        if isinstance(default, bool):
            if isinstance(value, str):
                return value.strip().lower() in ("1", "true", "yes", "on", "是")
            return bool(value)
        if isinstance(default, int) and not isinstance(default, bool):
            return int(float(value))
        if isinstance(default, float):
            return float(value)
        if isinstance(default, str):
            return str(value)
    except (TypeError, ValueError):
        return default
    return value


def normalize(cfg: Dict[str, Any]) -> Dict[str, Any]:
    out = dict(DEFAULTS)
    for key, default in DEFAULTS.items():
        if key in cfg and cfg[key] is not None:
            out[key] = _coerce(key, cfg[key], default)

    out["base_url"] = str(out["base_url"]).strip().rstrip("/")
    out["refresh_seconds"] = max(15, min(3600, out["refresh_seconds"]))
    out["timeout_seconds"] = max(3, min(60, out["timeout_seconds"]))
    out["low_threshold"] = max(0.0, out["low_threshold"])
    out["critical_threshold"] = max(0.0, min(out["low_threshold"], out["critical_threshold"]))
    out["opacity"] = max(0.35, min(1.0, out["opacity"]))
    if out["theme"] not in ("dark", "light", "midnight"):
        out["theme"] = "dark"
    for axis in ("window_x", "window_y"):
        if out[axis] is not None:
            try:
                out[axis] = int(out[axis])
            except (TypeError, ValueError):
                out[axis] = None
    return out


def load() -> Dict[str, Any]:
    cfg: Dict[str, Any] = {}
    path = config_path()
    if os.path.isfile(path):
        try:
            with open(path, "r", encoding="utf-8") as fh:
                raw = json.load(fh)
            if isinstance(raw, dict):
                cfg = raw
        except (OSError, ValueError) as exc:
            print("[config] 读取 %s 失败，使用默认配置: %s" % (path, exc))

    # 兼容用户从示例文件复制过来的键名
    for alias, canonical in (("apikey", "api_key"), ("apiKey", "api_key"), ("key", "api_key")):
        if alias in cfg and "api_key" not in cfg:
            cfg["api_key"] = cfg.pop(alias)

    cfg = normalize(cfg)

    if os.environ.get(ENV_API_KEY, "").strip():
        cfg["api_key"] = os.environ[ENV_API_KEY].strip()
    if os.environ.get(ENV_BASE_URL, "").strip():
        cfg["base_url"] = os.environ[ENV_BASE_URL].strip().rstrip("/")
    return cfg


def save(cfg: Dict[str, Any]) -> str:
    """原子写盘（同目录临时文件 + 替换），避免刷新中途写入把配置写坏。"""
    path = config_path()
    data = normalize(cfg)
    directory = os.path.dirname(path) or "."
    os.makedirs(directory, exist_ok=True)
    fd, tmp = tempfile.mkstemp(prefix=".settings-", suffix=".tmp", dir=directory)
    try:
        with os.fdopen(fd, "w", encoding="utf-8") as fh:
            json.dump(data, fh, ensure_ascii=False, indent=2)
            fh.flush()
            os.fsync(fh.fileno())
        os.replace(tmp, path)
    except BaseException:
        try:
            os.unlink(tmp)
        except OSError:
            pass
        raise
    return path


def mask_key(key: str) -> str:
    key = (key or "").strip()
    if not key:
        return "(未设置)"
    if len(key) <= 10:
        return key[:2] + "*" * max(0, len(key) - 2)
    return "%s...%s" % (key[:6], key[-4:])
