import unreal,sys,importlib
from pathlib import Path
sys.path.insert(0,str(Path(unreal.Paths.project_dir(),'Scripts')))
import VerifySaberNeutralTrailPIE
NeutralTrailCheck=importlib.reload(VerifySaberNeutralTrailPIE).NeutralTrailCheck
unreal._thunder_trail_check=NeutralTrailCheck(unreal.AscendElement.THUNDER,'NS_Katana_ThunderTrail019','DA_SaberFX_Thunder','SaberThunderTrailPIE','NS_Katana_ThunderParticles019')
