import unreal,sys
from pathlib import Path
sys.path.insert(0,str(Path(unreal.Paths.project_dir(),'Scripts')))
import importlib,VerifySaberNeutralTrailPIE
NeutralTrailCheck=importlib.reload(VerifySaberNeutralTrailPIE).NeutralTrailCheck
unreal._wind_trail_check=NeutralTrailCheck(unreal.AscendElement.WIND,'NS_Katana_WindTrail003','DA_SaberFX_Wind','SaberWindTrailPIE','NS_Katana_WindParticles003')
