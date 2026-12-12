"""Create the procedural Slime enemy after compiling ProjectAscend.

First run RebuildSlimeMaterial.py to serialize the source material recipe with
this project's engine, then run this script through Scripts/RunEditorPython.py.
Existing Slime profile tuning is preserved when this script is run again.
"""
import unreal


PROFILE_PATH = '/Game/Characters/Enemies/Configuration/DA_Slime'
BLUEPRINT_PATH = '/Game/Blueprints/AI/BP_Slime'
MATERIAL_PATH = '/Game/Slime/M_Slime'

library = unreal.EditorAssetLibrary
asset_tools = unreal.AssetToolsHelpers.get_asset_tools()
assert not unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).is_in_play_in_editor(), 'Stop PIE before creating Slime assets.'
assert hasattr(unreal, 'AscendSlimeCharacter') and hasattr(unreal, 'AscendSlimeProfile'), 'Build the Slime C++ module and restart the editor first.'

# The source material recipe is rebuilt locally at its original package path;
# its binary package was saved with newer custom versions than this engine.
unreal.AssetRegistryHelpers.get_asset_registry().scan_paths_synchronous(['/Game/Slime'], True)


def load(path):
    asset = unreal.load_asset(path)
    assert asset, 'Missing asset: ' + path
    return asset


def save(asset):
    assert library.save_loaded_asset(asset, only_if_is_dirty=False), asset.get_path_name()


material = load(MATERIAL_PATH)
assert isinstance(material, unreal.MaterialInterface)
profile = load(PROFILE_PATH) if library.does_asset_exist(PROFILE_PATH) else None
if profile is None:
    factory = unreal.DataAssetFactory()
    factory.set_editor_property('data_asset_class', unreal.AscendSlimeProfile)
    profile = asset_tools.create_asset('DA_Slime', '/Game/Characters/Enemies/Configuration', unreal.AscendSlimeProfile, factory)
    assert profile
    # Native defaults own health, movement and the procedural attack timing.
    # All of these remain editable together on the enemy configuration asset.
    profile.set_editor_property('slime_material', material)
    profile.set_editor_property('element_profile', load('/Game/Combat/Elements/DA_Elements'))
    profile.set_editor_property('energy_profile', load('/Game/Combat/Energy/DA_EnergyDrop'))
    profile.set_editor_property('drops_energy_on_death', True)
    profile.set_editor_property('can_absorb_energy', False)
    save(profile)
assert isinstance(profile, unreal.AscendSlimeProfile), 'DA_Slime already exists with an incompatible asset type.'
assert profile.get_editor_property('slime_material'), 'Assign the Slime material in DA_Slime.'

blueprint = load(BLUEPRINT_PATH) if library.does_asset_exist(BLUEPRINT_PATH) else None
if blueprint is None:
    # A fresh native child avoids importing humanoid meshes, animation graphs,
    # startup abilities or Blueprint events from existing enemy archetypes.
    factory = unreal.BlueprintFactory()
    factory.set_editor_property('parent_class', unreal.AscendSlimeCharacter)
    blueprint = asset_tools.create_asset('BP_Slime', '/Game/Blueprints/AI', unreal.Blueprint, factory)
    assert blueprint
    unreal.BlueprintEditorLibrary.compile_blueprint(blueprint)
    slime = unreal.get_default_object(blueprint.generated_class())
    assert isinstance(slime, unreal.AscendSlimeCharacter)
    slime.set_editor_property('enemy_profile', profile)
    assert slime.apply_character_profile()
    health_bar = slime.get_component_by_class(unreal.WidgetComponent)
    assert health_bar, 'The native Slime character must supply its health bar component.'
    widget_class = unreal.load_class(None, '/Game/UI/WBP_WorldHealthBar.WBP_WorldHealthBar_C')
    assert widget_class
    health_bar.set_editor_property('widget_class', widget_class)
    unreal.BlueprintEditorLibrary.compile_blueprint(blueprint)
    save(blueprint)

assert isinstance(blueprint, unreal.Blueprint), 'BP_Slime already exists with an incompatible asset type.'
slime = unreal.get_default_object(blueprint.generated_class())
assert isinstance(slime, unreal.AscendSlimeCharacter), 'BP_Slime must inherit AscendSlimeCharacter.'
assert slime.get_editor_property('enemy_profile') == profile, 'BP_Slime is bound to a different enemy profile.'
assert slime.get_resolved_character_profile() == profile
assert slime.get_component_by_class(unreal.SlimeSimulationComponent)
assert slime.get_component_by_class(unreal.ProceduralMeshComponent)
unreal.log('SLIME_ENEMY_SETUP_COMPLETE ' + BLUEPRINT_PATH + ' -> ' + PROFILE_PATH)
