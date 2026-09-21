# -*- coding: utf-8 -*-
"""支持 python -m apibalance 直接启动挂件。"""

from . import config as config_mod
from . import ui

if __name__ == "__main__":
    ui.run(config_mod.load())
