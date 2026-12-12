"""Build the Blast Step world-space writers from the Archer fire systems."""
from pathlib import Path
import unreal as u

lib=u.EditorAssetLibrary
editor=u.AscendEnergyEditorLibrary
base='/Game/ArtAsset/VFX/Niagara/Archer/NS_Archer_'
spell=u.load_asset('/Game/Combat/Magic/DA_Archer_BlastStep')

def variant(name, source):
    path=base+'BlastStep_'+name
    return u.load_asset(path) if lib.does_asset_exist(path) else lib.duplicate_asset(base+source,path)

impact=variant('Ring','HeavyAttack_Tornado')
assert editor.configure_blast_ring(impact, 960, 68., 9., 6200., .36)
trail=variant('Retreat','LightAttack_Arrow')
if editor.get_niagara_emitter_count(trail)==3:
    assert editor.configure_blast_step_trail(trail)
for fx in [impact,trail]:
    assert editor.get_niagara_emitter_count(fx)==2
    assert editor.has_niagara_user_parameter(fx,'User.NinjaWorldToCanvas')
    assert lib.save_loaded_asset(fx,False)
spell.set_editor_property('BlastImpactFX',impact)
spell.set_editor_property('BlastImpactScale',1.)
# End the source after the first outward front. The canvas advects the remaining heat.
spell.set_editor_property('BlastImpactDuration',.29)
spell.set_editor_property('RetreatTrailFX',trail)
spell.set_editor_property('FinalExplosionFX',None)
assert spell.is_valid_definition() and lib.save_loaded_asset(spell,False)
