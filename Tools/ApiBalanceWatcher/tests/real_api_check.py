# -*- coding: utf-8 -*-
"""真实接口连通性检查（可选，需自备 Key）。

不写任何文件、不打印 Key，只发一次 GET /user/balance 并把结果打出来。

用法：
    set DEEPSEEK_API_KEY=sk-xxxx
    python tests\\real_api_check.py
"""

from __future__ import annotations

import os
import sys

sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__))))

from apibalance.client import fetch_balance  # noqa: E402


def main() -> int:
    key = os.environ.get("DEEPSEEK_API_KEY", "").strip()
    base_url = os.environ.get("DEEPSEEK_BASE_URL", "https://api.deepseek.com").strip()
    if not key:
        print("未设置 DEEPSEEK_API_KEY，跳过真实接口检查。")
        print("如需验证：set DEEPSEEK_API_KEY=sk-xxxx 后重跑本脚本。")
        return 0

    print("请求 %s/user/balance （Key 已隐藏，长度 %d）…" % (base_url.rstrip("/"), len(key)), flush=True)
    result = fetch_balance(key, base_url, timeout=20)
    if not result.ok:
        print("失败：%s" % result.error_message)
        print("  error_kind=%s" % result.error_kind)
        return 1

    print("成功。is_available=%s" % result.is_available)
    for info in result.balances:
        print("  %s 总余额 %s | 充值 %.2f | 赠送 %.2f" % (
            info.currency, info.amount_text(), info.topped_up, info.granted))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
