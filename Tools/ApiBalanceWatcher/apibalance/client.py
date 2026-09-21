# -*- coding: utf-8 -*-
"""DeepSeek 余额接口客户端（仅标准库）。

接口：GET {base_url}/user/balance
鉴权：Authorization: Bearer <api_key>
响应：
    {
      "is_available": true,
      "balance_infos": [
        {"currency": "CNY", "total_balance": "110.00",
         "granted_balance": "10.00", "topped_up_balance": "100.00"}
      ]
    }
文档：https://api-docs.deepseek.com/api/get-user-balance
"""

from __future__ import annotations

import json
import socket
import time
import urllib.error
import urllib.parse
import urllib.request
from dataclasses import dataclass, field
from typing import Any, Dict, List, Optional

USER_AGENT = "ApiBalanceWatcher/1.0 (+tkinter; Windows desktop widget)"

# 错误分类 -> 界面上给出的中文提示
ERROR_MESSAGES = {
    "no_key": "未配置 API Key",
    "auth": "API Key 无效或无权限 (401/403)",
    "rate_limit": "触发限流，稍后重试 (429)",
    "server": "服务端错误",
    "timeout": "请求超时",
    "network": "网络不可达",
    "parse": "响应格式异常",
    "http": "请求失败",
}


@dataclass
class BalanceInfo:
    currency: str
    total: float
    granted: float
    topped_up: float

    @property
    def symbol(self) -> str:
        return {"CNY": "¥", "USD": "$", "EUR": "€"}.get(self.currency, "")

    def amount_text(self) -> str:
        return "%s%.2f" % (self.symbol, self.total)

    def breakdown(self) -> str:
        parts = []
        if self.topped_up:
            parts.append("充值 %s%.2f" % (self.symbol, self.topped_up))
        if self.granted:
            parts.append("赠送 %s%.2f" % (self.symbol, self.granted))
        return "  ".join(parts)


@dataclass
class BalanceResult:
    ok: bool
    is_available: Optional[bool] = None
    balances: List[BalanceInfo] = field(default_factory=list)
    error_kind: str = ""
    error_detail: str = ""
    fetched_at: float = field(default_factory=time.time)

    @property
    def error_message(self) -> str:
        if self.ok:
            return ""
        base = ERROR_MESSAGES.get(self.error_kind, "未知错误")
        # 服务端给了具体原因就带上，方便直接看出是 Key 过期还是限流
        if self.error_detail and self.error_detail not in base:
            return "%s：%s" % (base, self.error_detail)
        return base

    def primary(self) -> Optional[BalanceInfo]:
        """优先人民币，其次美元，最后取第一个。"""
        if not self.balances:
            return None
        for code in ("CNY", "USD"):
            for info in self.balances:
                if info.currency == code:
                    return info
        return self.balances[0]

    def others(self) -> List[BalanceInfo]:
        primary = self.primary()
        return [b for b in self.balances if b is not primary]


def _to_float(value: Any) -> float:
    if value is None:
        return 0.0
    try:
        return float(str(value).strip())
    except (TypeError, ValueError):
        return 0.0


def parse_balance(payload: Dict[str, Any]) -> BalanceResult:
    """把接口返回的 JSON 解析为 BalanceResult（不做网络请求，便于单测）。"""
    if not isinstance(payload, dict):
        return BalanceResult(ok=False, error_kind="parse", error_detail="响应不是 JSON 对象")

    raw_infos = payload.get("balance_infos")
    if raw_infos is None:
        return BalanceResult(ok=False, error_kind="parse", error_detail="缺少 balance_infos 字段")
    if not isinstance(raw_infos, list):
        return BalanceResult(ok=False, error_kind="parse", error_detail="balance_infos 不是数组")

    balances: List[BalanceInfo] = []
    for item in raw_infos:
        if not isinstance(item, dict):
            continue
        currency = str(item.get("currency") or "?").upper()
        balances.append(
            BalanceInfo(
                currency=currency,
                total=_to_float(item.get("total_balance")),
                granted=_to_float(item.get("granted_balance")),
                topped_up=_to_float(item.get("topped_up_balance")),
            )
        )

    if not balances:
        return BalanceResult(ok=False, error_kind="parse", error_detail="balance_infos 为空")

    is_available = payload.get("is_available")
    return BalanceResult(
        ok=True,
        is_available=bool(is_available) if is_available is not None else None,
        balances=balances,
    )


def fetch_balance(api_key: str, base_url: str, timeout: float = 15.0) -> BalanceResult:
    """请求一次余额。任何异常都折叠成 BalanceResult，不向上抛。"""
    api_key = (api_key or "").strip()
    if not api_key:
        return BalanceResult(ok=False, error_kind="no_key")

    url = "%s/user/balance" % (base_url or "").strip().rstrip("/")
    if not url.lower().startswith(("http://", "https://")):
        return BalanceResult(ok=False, error_kind="network", error_detail="base_url 非法")

    request = urllib.request.Request(
        url,
        method="GET",
        headers={
            "Authorization": "Bearer %s" % api_key,
            "Accept": "application/json",
            "User-Agent": USER_AGENT,
        },
    )
    # 本机调试用的 mock 服务不应被系统代理带走
    if urllib.parse.urlsplit(url).hostname in ("127.0.0.1", "localhost", "::1"):
        opener = urllib.request.build_opener(urllib.request.ProxyHandler({}))
    else:
        opener = urllib.request.build_opener()

    try:
        with opener.open(request, timeout=timeout) as response:
            body = response.read().decode("utf-8", errors="replace")
    except urllib.error.HTTPError as exc:
        detail = _http_error_detail(exc)
        if exc.code in (401, 403):
            kind = "auth"
        elif exc.code == 429:
            kind = "rate_limit"
        elif exc.code >= 500:
            kind = "server"
        else:
            kind = "http"
        return BalanceResult(ok=False, error_kind=kind, error_detail=detail or "HTTP %d" % exc.code)
    except socket.timeout:
        return BalanceResult(ok=False, error_kind="timeout", error_detail="连接超时")
    except urllib.error.URLError as exc:
        reason = exc.reason
        # 连接被拒 / 域名解析失败 / 代理不可用都归到 network，只有真超时才算 timeout
        if isinstance(reason, socket.timeout):
            return BalanceResult(ok=False, error_kind="timeout", error_detail="连接超时")
        return BalanceResult(ok=False, error_kind="network", error_detail=str(reason))
    except (OSError, ValueError) as exc:
        return BalanceResult(ok=False, error_kind="network", error_detail=str(exc))

    try:
        payload = json.loads(body)
    except ValueError:
        return BalanceResult(ok=False, error_kind="parse", error_detail="响应不是合法 JSON")
    return parse_balance(payload)


def _http_error_detail(exc: urllib.error.HTTPError) -> str:
    """尽力从错误体里取出 message，取不到就留空。"""
    try:
        body = exc.read().decode("utf-8", errors="replace")
        payload = json.loads(body)
        if isinstance(payload, dict):
            error = payload.get("error")
            if isinstance(error, dict) and error.get("message"):
                return str(error["message"])
            if payload.get("message"):
                return str(payload["message"])
    except Exception:
        pass
    return ""
