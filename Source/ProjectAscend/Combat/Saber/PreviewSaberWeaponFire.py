"""Hold the verified Fire phase briefly for visual inspection, then finish PIE."""
import runpy
from pathlib import Path
import unreal
unreal._weapon_fire_hold_seconds = 40.
try:
    runpy.run_path(str(Path(__file__).with_name('VerifySaberWeaponNinjaPIE.py')))
finally:
    del unreal._weapon_fire_hold_seconds
