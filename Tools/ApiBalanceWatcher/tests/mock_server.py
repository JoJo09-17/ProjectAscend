# -*- coding: utf-8 -*-
"""测试用：模拟 DeepSeek /user/balance，并校验请求头。"""

from __future__ import annotations

import json
import threading
import time
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from typing import Any, Dict, List, Optional, Tuple


class _HttpServer(ThreadingHTTPServer):
    daemon_threads = True
    block_on_close = False  # 否则 hang 模式的线程会吊住 server_close()
    allow_reuse_address = True

GOOD_PAYLOAD: Dict[str, Any] = {
    "is_available": True,
    "balance_infos": [
        {
            "currency": "CNY",
            "total_balance": "128.60",
            "granted_balance": "8.60",
            "topped_up_balance": "120.00",
        }
    ],
}

MULTI_PAYLOAD: Dict[str, Any] = {
    "is_available": True,
    "balance_infos": [
        {"currency": "CNY", "total_balance": "6.40", "granted_balance": "0.00", "topped_up_balance": "6.40"},
        {"currency": "USD", "total_balance": "1.25", "granted_balance": "0.00", "topped_up_balance": "1.25"},
    ],
}

EMPTY_PAYLOAD: Dict[str, Any] = {"is_available": True, "balance_infos": []}


class MockBalanceServer:
    """可切换响应的本机 HTTP 服务。

    mode: ok | multi | empty | malformed | 401 | 429 | 500 | hang
    """

    def __init__(self, mode: str = "ok") -> None:
        self.mode = mode
        self.requests: List[Tuple[str, Optional[str]]] = []
        self._server: Optional[_HttpServer] = None
        self._thread: Optional[threading.Thread] = None
        self._lock = threading.Lock()

    # ------------------------------------------------------------- 生命周期
    def start(self) -> "MockBalanceServer":
        outer = self

        class Handler(BaseHTTPRequestHandler):
            protocol_version = "HTTP/1.1"

            def log_message(self, *_args):  # 静音
                pass

            def do_GET(self):  # noqa: N802
                with outer._lock:
                    outer.requests.append((self.path, self.headers.get("Authorization")))
                    mode = outer.mode

                if mode == "hang":
                    # 分片睡眠：服务器关闭时能尽快退出，不会吊住 server_close()
                    deadline = time.time() + 30
                    while time.time() < deadline and not outer._stopping:
                        time.sleep(0.2)
                    return
                if mode == "401":
                    return self._json(401, {"error": {"message": "Authentication Fails"}})
                if mode == "429":
                    return self._json(429, {"error": {"message": "Rate limit reached"}})
                if mode == "500":
                    return self._json(500, {"error": {"message": "Internal Server Error"}})
                if mode == "malformed":
                    body = b"<html>not json</html>"
                    self.send_response(200)
                    self.send_header("Content-Type", "text/html")
                    self.send_header("Content-Length", str(len(body)))
                    self.end_headers()
                    self.wfile.write(body)
                    return
                if mode == "multi":
                    return self._json(200, MULTI_PAYLOAD)
                if mode == "empty":
                    return self._json(200, EMPTY_PAYLOAD)
                return self._json(200, GOOD_PAYLOAD)

            def _json(self, status: int, payload: Dict[str, Any]) -> None:
                body = json.dumps(payload).encode("utf-8")
                self.send_response(status)
                self.send_header("Content-Type", "application/json")
                self.send_header("Content-Length", str(len(body)))
                self.end_headers()
                self.wfile.write(body)

        self._stopping = False
        self._server = _HttpServer(("127.0.0.1", 0), Handler)
        self._thread = threading.Thread(target=self._server.serve_forever, daemon=True)
        self._thread.start()
        return self

    @property
    def base_url(self) -> str:
        host, port = self._server.server_address[:2]
        return "http://%s:%d" % (host, port)

    def set_mode(self, mode: str) -> None:
        with self._lock:
            self.mode = mode

    def stop(self) -> None:
        if self._server is not None:
            self._stopping = True
            self._server.shutdown()
            self._server.server_close()
            self._server = None

    def __enter__(self) -> "MockBalanceServer":
        return self.start()

    def __exit__(self, *_exc) -> None:
        self.stop()
