"""Compatibility entry point for progression and per-element save acceptance.

Both test profiles are isolated; no personal save is overwritten.
"""
from pathlib import Path

script = Path(__file__).with_name('VerifyPhysicalScrollPickupPIE.py')
exec(compile(script.read_text(encoding='utf-8'), str(script), 'exec'),
     {'__name__': '__main__', '__file__': str(script)})
