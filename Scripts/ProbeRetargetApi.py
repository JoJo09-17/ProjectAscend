import unreal
from pathlib import Path
names = sorted(n for n in dir(unreal) if 'Retarget' in n or 'IKRig' in n)
Path(unreal.Paths.project_saved_dir(), 'RetargetApi.txt').write_text('\n'.join(names))
unreal.log('RETARGET_API_DONE')
