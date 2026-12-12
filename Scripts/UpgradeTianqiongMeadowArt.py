"""Compatibility entry point: Tianqiong now shares SkyCity's existing art setup."""
from pathlib import Path
import runpy
runpy.run_path(str(Path(__file__).with_name('SyncTianqiongSkyCityVisuals.py')), run_name='__main__')
