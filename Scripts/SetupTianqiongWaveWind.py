"""Reuse SkyCity's saved Wave motor and field without independently tuning them."""
from pathlib import Path
import runpy
module = runpy.run_path(str(Path(__file__).with_name('SyncTianqiongSkyCityVisuals.py')))
print('TIANQIONG_WAVE_READY', module['sync_scene'](wind_only=True))
