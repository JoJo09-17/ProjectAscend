import runpy
from pathlib import Path
import unreal
unreal._katana_binding_profile_path = '/Game/ArtAsset/Character/HellGirl/Gameplay/Configuration/DA_Saber_HellGirl'
try:
    runpy.run_path(str(Path(unreal.Paths.project_dir(), 'Scripts/BindSaberKatanaNiagara.py')))
finally:
    del unreal._katana_binding_profile_path
