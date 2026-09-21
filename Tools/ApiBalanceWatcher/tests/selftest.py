# -*- coding: utf-8 -*-
"""单元测试：解析、错误分类、配置、展示格式化。

运行：python tests\\selftest.py
"""

from __future__ import annotations

import os
import sys
import unittest

sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__))))

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))

from apibalance import config as config_mod  # noqa: E402
from apibalance import theme as theme_mod  # noqa: E402
from apibalance.client import fetch_balance, parse_balance  # noqa: E402
from apibalance.ui import BalanceWatcher, _human_ago, _human_countdown  # noqa: E402

from mock_server import GOOD_PAYLOAD, MULTI_PAYLOAD, MockBalanceServer  # noqa: E402


class TestParse(unittest.TestCase):
    def test_官方示例响应(self):
        result = parse_balance(dict(GOOD_PAYLOAD))
        self.assertTrue(result.ok)
        self.assertTrue(result.is_available)
        self.assertEqual(len(result.balances), 1)
        info = result.primary()
        self.assertEqual(info.currency, "CNY")
        self.assertAlmostEqual(info.total, 128.60)
        self.assertAlmostEqual(info.granted, 8.60)
        self.assertAlmostEqual(info.topped_up, 120.00)
        self.assertEqual(info.amount_text(), "¥128.60")
        self.assertIn("充值 ¥120.00", info.breakdown())
        self.assertIn("赠送 ¥8.60", info.breakdown())

    def test_优先人民币(self):
        result = parse_balance(dict(MULTI_PAYLOAD))
        self.assertTrue(result.ok)
        self.assertEqual(result.primary().currency, "CNY")
        self.assertEqual([b.currency for b in result.others()], ["USD"])
        self.assertEqual(result.others()[0].amount_text(), "$1.25")

    def test_余额不足标记(self):
        result = parse_balance({"is_available": False, "balance_infos": GOOD_PAYLOAD["balance_infos"]})
        self.assertTrue(result.ok)
        self.assertFalse(result.is_available)

    def test_缺字段与脏数据不崩(self):
        result = parse_balance({"is_available": True, "balance_infos": [{"currency": "cny"}]})
        self.assertTrue(result.ok)
        self.assertEqual(result.primary().total, 0.0)
        self.assertEqual(result.primary().currency, "CNY")

    def test_非法载荷(self):
        for payload, _desc in (
            ([], "数组"),
            ({}, "空对象"),
            ({"is_available": True}, "缺 balance_infos"),
            ({"balance_infos": "oops"}, "类型错误"),
            ({"balance_infos": []}, "空数组"),
        ):
            result = parse_balance(payload)
            self.assertFalse(result.ok, _desc)
            self.assertEqual(result.error_kind, "parse", _desc)

    def test_字符串数字(self):
        result = parse_balance({"balance_infos": [{"currency": "USD", "total_balance": "12.345"}]})
        self.assertAlmostEqual(result.primary().total, 12.345)


class TestHttp(unittest.TestCase):
    def test_正常请求与请求头(self):
        with MockBalanceServer("ok") as server:
            result = fetch_balance("sk-test-key", server.base_url, timeout=5)
            self.assertTrue(result.ok, result.error_message)
            self.assertAlmostEqual(result.primary().total, 128.60)
            path, auth = server.requests[0]
            self.assertEqual(path, "/user/balance")
            self.assertEqual(auth, "Bearer sk-test-key")

    def test_401_鉴权(self):
        with MockBalanceServer("401") as server:
            result = fetch_balance("bad-key", server.base_url, timeout=5)
            self.assertFalse(result.ok)
            self.assertEqual(result.error_kind, "auth")
            self.assertIn("API Key", result.error_message)
            # 错误体里的 message 要能带出来，方便定位
            self.assertIn("Authentication", result.error_message)

    def test_429_限流(self):
        with MockBalanceServer("429") as server:
            result = fetch_balance("sk-test-key", server.base_url, timeout=5)
            self.assertEqual(result.error_kind, "rate_limit")

    def test_500_服务端(self):
        with MockBalanceServer("500") as server:
            result = fetch_balance("sk-test-key", server.base_url, timeout=5)
            self.assertEqual(result.error_kind, "server")
            self.assertIn("Internal Server Error", result.error_message)

    def test_非_JSON_响应(self):
        with MockBalanceServer("malformed") as server:
            result = fetch_balance("sk-test-key", server.base_url, timeout=5)
            self.assertEqual(result.error_kind, "parse")

    def test_超时(self):
        with MockBalanceServer("hang") as server:
            result = fetch_balance("sk-test-key", server.base_url, timeout=1)
            self.assertEqual(result.error_kind, "timeout")

    def test_端口未监听(self):
        # 已关闭的端口：连接被拒必须报 network，不能误报成超时
        result = fetch_balance("sk-test-key", "http://127.0.0.1:1", timeout=5)
        self.assertEqual(result.error_kind, "network")

    def test_空_key_不发请求(self):
        result = fetch_balance("   ", "http://127.0.0.1:1", timeout=2)
        self.assertEqual(result.error_kind, "no_key")

    def test_非法_base_url(self):
        result = fetch_balance("sk-test-key", "api.deepseek.com", timeout=2)
        self.assertEqual(result.error_kind, "network")


class TestPolicy(unittest.TestCase):
    def test_退避阶梯(self):
        steps = [BalanceWatcher._next_delay_for(n) for n in range(1, 9)]
        self.assertEqual(steps[0], 30)
        self.assertEqual(steps[-1], 900)
        self.assertEqual(steps, sorted(steps), "退避必须单调不减")

    def test_状态分档(self):
        self.assertEqual(theme_mod.status_level(0, 10, 3), "depleted")
        self.assertEqual(theme_mod.status_level(1, 10, 3), "critical")
        self.assertEqual(theme_mod.status_level(3, 10, 3), "critical")
        self.assertEqual(theme_mod.status_level(5, 10, 3), "low")
        self.assertEqual(theme_mod.status_level(50, 10, 3), "normal")

    def test_时间文案(self):
        self.assertEqual(_human_ago(3), "刚刚更新")
        self.assertEqual(_human_ago(45), "45 秒前")
        self.assertEqual(_human_ago(120), "2 分钟前")
        self.assertEqual(_human_countdown(45), "45s 后重试")
        self.assertEqual(_human_countdown(120), "2m 后重试")

    def test_状态文案够短不挤行(self):
        """状态栏只有约 150px 宽，文案必须短。"""
        from apibalance.ui import _human_ago

        for text in ("刚刚更新 · 偏低", "离线 · 上次数据", "余额不足 · 接口停用", _human_ago(3600)):
            self.assertLessEqual(len(text), 12, text)


class TestConfig(unittest.TestCase):
    def test_越界值被收敛(self):
        cfg = config_mod.normalize(
            {
                "refresh_seconds": 1,
                "opacity": 5,
                "low_threshold": -3,
                "critical_threshold": 99,
                "theme": "rainbow",
                "base_url": "https://api.deepseek.com/",
            }
        )
        self.assertEqual(cfg["refresh_seconds"], 15)
        self.assertEqual(cfg["opacity"], 1.0)
        self.assertEqual(cfg["low_threshold"], 0.0)
        self.assertEqual(cfg["critical_threshold"], 0.0, "严重阈值不得超过提醒阈值")
        self.assertEqual(cfg["theme"], "dark")
        self.assertEqual(cfg["base_url"], "https://api.deepseek.com")

    def test_类型脏数据回退默认(self):
        cfg = config_mod.normalize({"refresh_seconds": "abc", "always_on_top": "yes", "window_x": "12"})
        self.assertEqual(cfg["refresh_seconds"], 60)
        self.assertTrue(cfg["always_on_top"])
        self.assertEqual(cfg["window_x"], 12)

    def test_键名别名(self):
        self.assertIn("api_key", config_mod.DEFAULTS)
        # apikey -> api_key 的兼容在 load() 里，这里直接验证默认键完整
        for key in ("api_key", "base_url", "refresh_seconds", "theme", "opacity"):
            self.assertIn(key, config_mod.DEFAULTS)

    def test_落盘与回读(self):
        import json

        path = os.path.join(ROOT, ".abw-settings-test.json")
        os.environ[config_mod.ENV_CONFIG_PATH] = path
        try:
            saved = config_mod.save({"api_key": "sk-中文测试", "refresh_seconds": 300, "theme": "light"})
            self.assertEqual(saved, path)
            self.assertTrue(os.path.isfile(path))
            with open(path, "r", encoding="utf-8") as fh:
                raw = json.load(fh)
            self.assertEqual(raw["api_key"], "sk-中文测试")
            loaded = config_mod.load()
            self.assertEqual(loaded["refresh_seconds"], 300)
            self.assertEqual(loaded["theme"], "light")
        finally:
            os.environ.pop(config_mod.ENV_CONFIG_PATH, None)
            for leftover in (path, path + ".tmp"):
                if os.path.isfile(leftover):
                    os.unlink(leftover)

    def test_环境变量优先(self):
        os.environ[config_mod.ENV_API_KEY] = "sk-from-env"
        try:
            self.assertEqual(config_mod.load()["api_key"], "sk-from-env")
        finally:
            os.environ.pop(config_mod.ENV_API_KEY, None)

    def test_密钥脱敏(self):
        self.assertEqual(config_mod.mask_key(""), "(未设置)")
        self.assertEqual(config_mod.mask_key("sk-abcdefghijklmn"), "sk-abc...klmn")


if __name__ == "__main__":
    unittest.main(verbosity=2)
