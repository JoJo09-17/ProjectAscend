"""Read-only Unreal checks for the migrated material and generated Slime assets.

Run: python Scripts/RunEditorPython.py Scripts/VerifySlimeAssets.py
This validates asset wiring; runtime deformation/combat require PIE validation.
"""
import json
from pathlib import Path

import unreal


PROFILE_PATH = '/Game/Characters/Enemies/Configuration/DA_Slime'
BLUEPRINT_PATH = '/Game/Blueprints/AI/BP_Slime'

library = unreal.EditorAssetLibrary
registry = unreal.AssetRegistryHelpers.get_asset_registry()
profile = unreal.load_asset(PROFILE_PATH)
blueprint = unreal.load_asset(BLUEPRINT_PATH)
assert isinstance(profile, unreal.AscendSlimeProfile), PROFILE_PATH
material = profile.get_editor_property('slime_material')
assert isinstance(material, unreal.MaterialInterface), 'DA_Slime must reference its authored material.'
MATERIAL_PATH = material.get_path_name().split('.')[0]
registry.scan_paths_synchronous([MATERIAL_PATH.rsplit('/', 1)[0]], True)
assert isinstance(profile, unreal.AscendEnemyCharacterProfile)
assert isinstance(blueprint, unreal.Blueprint), BLUEPRINT_PATH
slime = unreal.get_default_object(blueprint.generated_class())
assert isinstance(slime, unreal.AscendSlimeCharacter)
assert slime.get_editor_property('enemy_profile') == profile
assert slime.get_resolved_character_profile() == profile
assert profile.get_editor_property('slime_material') == material

simulation = slime.get_component_by_class(unreal.SlimeSimulationComponent)
surface = slime.get_component_by_class(unreal.ProceduralMeshComponent)
skeletal_mesh = slime.get_component_by_class(unreal.SkeletalMeshComponent)
health_bar = slime.get_component_by_class(unreal.WidgetComponent)
hurtbox = slime.get_editor_property('slime_hurtbox')
assert simulation and surface and skeletal_mesh and health_bar and hurtbox
assert hurtbox.get_collision_enabled() == unreal.CollisionEnabled.QUERY_ONLY
assert hurtbox.get_collision_object_type() == unreal.CollisionChannel.ECC_PAWN
assert hurtbox.get_collision_response_to_channel(unreal.CollisionChannel.ECC_PAWN) == unreal.CollisionResponseType.ECR_OVERLAP
assert profile.get_editor_property('hurtbox_radius') > 0
assert profile.get_editor_property('hurtbox_half_height') > 0
assert profile.get_editor_property('hit_impulse_speed') > 0
assert profile.get_editor_property('death_impact_duration') > 0
hop_settings = {name: profile.get_editor_property(name) for name in (
    'hop_rest_duration', 'hop_windup_duration', 'hop_horizontal_speed', 'hop_vertical_speed')}
assert all(value > 0 for value in hop_settings.values())
fusion_settings = {name: profile.get_editor_property(name) for name in (
    'enable_fusion', 'fusion_radius')}
assert fusion_settings['enable_fusion'], 'Slime fusion must be enabled on the shipped profile.'
assert fusion_settings['fusion_radius'] == 100.0, 'Default fusion threshold must be one metre.'
assert simulation.get_editor_property('max_fusion_particles') == 0
# The profile may intentionally override the blueprint's base material with an
# authored instance. ApplyCharacterProfile installs it on the live component.
assert isinstance(simulation.get_editor_property('slime_material'), unreal.MaterialInterface)
assert isinstance(surface.get_material(0), unreal.MaterialInterface)
assert not skeletal_mesh.get_editor_property('skeletal_mesh_asset'), 'Slime must render its procedural surface.'
assert health_bar.get_editor_property('widget_class')
assert not profile.get_editor_property('ability_set'), 'Slime initializes native GAS without humanoid startup abilities.'
assert not profile.get_editor_property('combat_profile'), 'Slime uses its own procedural attack.'
assert profile.get_editor_property('max_health') > 0
assert profile.get_editor_property('attack_damage') > 0
assert profile.get_editor_property('attack_windup') > 0
assert profile.get_editor_property('attack_cooldown') > 0
assert profile.get_editor_property('element_profile')
assert profile.get_editor_property('energy_profile')
elements = slime.get_components_by_class(unreal.AscendElementComponent)
energy = slime.get_components_by_class(unreal.AscendEnergyComponent)
assert len(elements) == len(energy) == 1 and elements[0] == energy[0]
assert elements[0].get_editor_property('energy_profile') == profile.get_editor_property('energy_profile')

# Confirm every serialized material dependency can resolve in this project.
# The imported source has no texture/material-function packages of its own.
dependency_options = unreal.AssetRegistryDependencyOptions(
    include_hard_package_references=True, include_soft_package_references=True)
dependencies = sorted(str(name) for name in registry.get_dependencies(MATERIAL_PATH, dependency_options))
for package in dependencies:
    if not package.startswith('/Script/'):
        assert library.does_asset_exist(package), 'Unresolved material dependency: ' + package

report = {
    'status': 'passed',
    'blueprint': blueprint.get_path_name(),
    'profile': profile.get_path_name(),
    'material': material.get_path_name(),
    'blueprint_material': simulation.get_editor_property('slime_material').get_path_name(),
    'material_dependencies': dependencies,
    'simulation_component': simulation.get_name(),
    'surface_component': surface.get_name(),
    'hurtbox_component': hurtbox.get_name(),
    'hurtbox_radius': profile.get_editor_property('hurtbox_radius'),
    'hurtbox_half_height': profile.get_editor_property('hurtbox_half_height'),
    'hit_impulse_speed': profile.get_editor_property('hit_impulse_speed'),
    'death_impact_duration': profile.get_editor_property('death_impact_duration'),
    'hop_settings': hop_settings,
    'fusion_settings': fusion_settings,
    'max_health': profile.get_editor_property('max_health'),
    'attack_damage': profile.get_editor_property('attack_damage'),
    'attack_windup': profile.get_editor_property('attack_windup'),
    'attack_recovery': profile.get_editor_property('attack_recovery'),
    'attack_cooldown': profile.get_editor_property('attack_cooldown'),
}
report_path = Path(unreal.Paths.project_saved_dir()) / 'SlimeAssets.json'
report_path.write_text(json.dumps(report, indent=2), encoding='utf-8')
unreal.log('SLIME_ASSETS_VERIFIED ' + str(report_path))
