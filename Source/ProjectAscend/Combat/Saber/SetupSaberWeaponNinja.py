"""Enable fire-element blade inputs on the equipped Saber profile."""
import unreal

profile = unreal.load_asset('/Game/Combat/Melee/Profiles/DA_Saber_Manny')
elements = unreal.load_asset('/Game/Combat/Elements/DA_Elements')
assert profile and elements
fire = elements.canvas_styles[unreal.AscendElement.FIRE]
assert fire.preset and fire.output_material, 'Fire needs a configured Ninja preset and output material'
profile.set_editor_property('bFireWeaponNinjaTrace', True)
profile.set_editor_property('weapon_ninja_samples', 12)
package = profile.get_outer()
assert package.get_path_name() == '/Game/Combat/Melee/Profiles/DA_Saber_Manny'
assert unreal.EditorLoadingAndSavingUtils.save_packages([package], False)
print('SABER_WEAPON_NINJA_READY', profile.get_path_name(), fire.preset.get_path_name(), fire.output_material.get_path_name())
