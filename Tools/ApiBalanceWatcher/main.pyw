# -*- coding: utf-8 -*-
"""同 main.py，供 pythonw 无窗口启动使用。"""

from __future__ import annotations

import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

from apibalance import config as config_mod  # noqa: E402
from apibalance import ui  # noqa: E402

if __name__ == "__main__":
    ui.run(config_mod.load())
