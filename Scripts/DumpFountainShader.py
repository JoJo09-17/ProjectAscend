import unreal
from pathlib import Path
system = unreal.load_asset('/Game/ArtAsset/VFX/Niagara/NS_Fountain')
Path(unreal.Paths.project_saved_dir(), 'FountainWindShader.ush').write_text(unreal.AscendEnergyEditorLibrary.get_niagara_gpu_shader_text(system))
print('FOUNTAIN_SHADER_WRITTEN')
