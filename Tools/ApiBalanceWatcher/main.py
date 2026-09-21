# -*- coding: utf-8 -*-
"""API 余额监控 —— 启动入口。

用法：
    pythonw main.pyw      # 无控制台运行（推荐）
    python  main.py       # 带控制台，方便看报错
环境变量：
    DEEPSEEK_API_KEY      覆盖配置文件里的 Key
    DEEPSEEK_BASE_URL     覆盖接口地址（自建反代用）
    APIBALANCE_CONFIG     指定配置文件路径
"""

from __future__ import annotations

import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

from apibalance import config as config_mod  # noqa: E402
from apibalance import ui  # noqa: E402


def main() -> int:
    try:
        ui.run(config_mod.load())
    except KeyboardInterrupt:
        return 130
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
