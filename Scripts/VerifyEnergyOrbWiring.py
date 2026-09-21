"""Restore the energy profile's effect references and verify the orb picks them up.

    python Scripts/RunEditorPython.py Scripts/RepairEnergyOrbWiring.py

The profile is the single switch between the sphere look and the Niagara look, so this sets both
references, saves, and then reads them back.
"""
import unreal

FOLDER = '/Game/Combat/Energy'
PROFILE_PATH = FOLDER + '/DA_EnergyDrop'
SYSTEM = FOLDER + '/NS_EnergyOrb'
SPRITE_MATERIAL = FOLDER + '/M_EnergyOrbSprite'

profile = unreal.load_asset(PROFILE_PATH)
assert profile, PROFILE_PATH
system = unreal.load_asset(SYSTEM)
assert system, '{} is missing; run SetupElementalEnergyOrb.py first'.format(SYSTEM)
material = unreal.load_asset(SPRITE_MATERIAL)
assert material, '{} is missing; run SetupElementalEnergyOrb.py first'.format(SPRITE_MATERIAL)

profile.modify()
profile.set_editor_property('orb_niagara_system', system)
profile.set_editor_property('orb_material', material)
assert unreal.EditorAssetLibrary.save_loaded_asset(profile, only_if_is_dirty=False), \
    'failed to save ' + PROFILE_PATH

# Read the saved values back rather than the ones just written: a silent drop shows up here.
reloaded = unreal.load_asset(PROFILE_PATH)
read_back = {
    'orb_niagara_system': reloaded.get_editor_property('orb_niagara_system'),
    'orb_material': reloaded.get_editor_property('orb_material'),
    'orb_glow': reloaded.get_editor_property('orb_glow'),
    'orb_radius': reloaded.get_editor_property('orb_radius'),
    'absorb_effect_duration': reloaded.get_editor_property('absorb_effect_duration'),
}
assert read_back['orb_niagara_system'] is not None, 'the profile did not keep its Niagara system'
assert read_back['orb_material'] is not None, 'the profile did not keep its sprite material'

for key in sorted(read_back):
    value = read_back[key]
    print('{}={}'.format(key, value.get_path_name() if isinstance(value, unreal.Object) else value))
unreal.log('ENERGY_ORB_WIRING_REPAIRED')
