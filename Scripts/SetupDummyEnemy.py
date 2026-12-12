"""Create a passive enemy variant without changing the current encounter or shared presets."""
import unreal

library = unreal.EditorAssetLibrary
tools = unreal.AssetToolsHelpers.get_asset_tools()
path = '/Game/Blueprints/AI/BP_Dummy'
profile_path = '/Game/Combat/Dummy/DA_Dummy'
reference_class = library.load_blueprint_class('/Game/Blueprints/AI/BP_Saber')
assert reference_class
reference = unreal.get_default_object(reference_class)
profile = unreal.load_asset(profile_path) if library.does_asset_exist(profile_path) else None
if not profile:
    factory = unreal.DataAssetFactory()
    factory.set_editor_property('data_asset_class', unreal.AscendDummyProfile)
    profile = tools.create_asset('DA_Dummy', '/Game/Combat/Dummy', unreal.AscendDummyProfile, factory)
    assert profile
    profile.set_editor_property('max_health', 99999.0)
    profile.set_editor_property('damage_per_orb', 100.0)
    assert library.save_loaded_asset(profile, only_if_is_dirty=False)

bp = unreal.load_asset(path) if library.does_asset_exist(path) else None
if not bp:
    # Keep the normal enemy's mesh, UI, startup AbilitySet and Blueprint behavior.
    bp = library.duplicate_asset('/Game/Blueprints/BP_AscendEnemy', path)
    assert bp
current = unreal.get_default_object(bp.generated_class())
if not isinstance(current, unreal.AscendDummyEnemy) or not current.dummy_profile:
    unreal.BlueprintEditorLibrary.reparent_blueprint(bp, unreal.AscendDummyEnemy)
    unreal.BlueprintEditorLibrary.compile_blueprint(bp)
    dummy = unreal.get_default_object(bp.generated_class())
    assert isinstance(dummy, unreal.AscendDummyEnemy)
    dummy.set_editor_property('dummy_profile', profile)
    dummy.set_editor_property('auto_possess_ai', unreal.AutoPossessAI.DISABLED)
    dummy.set_editor_property('ai_controller_class', None)
    dummy.set_editor_property('ability_set', reference.get_editor_property('ability_set'))
    dummy.set_editor_property('default_attributes', reference.get_editor_property('default_attributes'))
    dummy.set_editor_property('death_ability_tag', reference.get_editor_property('death_ability_tag'))
    mesh = dummy.get_component_by_class(unreal.SkeletalMeshComponent)
    ref_mesh = reference.get_component_by_class(unreal.SkeletalMeshComponent)
    for prop in ['skeletal_mesh_asset', 'anim_class', 'relative_location', 'relative_rotation', 'relative_scale3d']:
        mesh.set_editor_property(prop, ref_mesh.get_editor_property(prop))
    for index, material in enumerate(ref_mesh.get_materials()):
        mesh.set_material(index, material)
    combat = dummy.get_component_by_class(unreal.AscendMeleeCombatComponent)
    combat.set_editor_property('profile', reference.get_component_by_class(unreal.AscendMeleeCombatComponent).profile)
    movement = dummy.get_component_by_class(unreal.CharacterMovementComponent)
    movement.set_editor_property('run_physics_with_no_controller', True)
    energy = dummy.get_component_by_class(unreal.AscendEnergyComponent)
    ref_energy = reference.get_component_by_class(unreal.AscendEnergyComponent)
    energy.set_editor_property('energy_profile', ref_energy.get_editor_property('energy_profile') or unreal.load_asset('/Game/Combat/Energy/DA_EnergyDrop'))
    energy.set_editor_property('drops_energy_on_death', False)
    energy.set_editor_property('can_absorb_energy', False)
    unreal.BlueprintEditorLibrary.compile_blueprint(bp)
    assert library.save_loaded_asset(bp, only_if_is_dirty=False)

dummy = unreal.get_default_object(bp.generated_class())
assert isinstance(dummy, unreal.AscendDummyEnemy)
assert dummy.dummy_profile == profile
assert dummy.get_component_by_class(unreal.AscendMeleeCombatComponent).profile == reference.get_component_by_class(unreal.AscendMeleeCombatComponent).profile
assert not dummy.get_component_by_class(unreal.AscendEnergyComponent).drops_energy_on_death

# The imported training prop has its own skeleton. Give it a reference-pose
# idle graph and a montage of its authored hit sequence; Manny montages cannot
# play on this mesh. The shared combat DA still supplies timing and hit FX.
visual_root = '/Game/ArtAsset/Character/Character/Dummy'
dummy_mesh = unreal.load_asset(visual_root + '/木头人')
hit_sequence = unreal.load_asset(visual_root + '/SQ_hit')
assert dummy_mesh and hit_sequence
dummy_skeleton = dummy_mesh.get_editor_property('skeleton')
assert hit_sequence.get_editor_property('skeleton') == dummy_skeleton
anim_path = '/Game/Combat/Dummy/ABP_Dummy'
anim_blueprint = unreal.load_asset(anim_path)
if not anim_blueprint:
    factory = unreal.AnimBlueprintFactory()
    factory.set_editor_property('target_skeleton', dummy_skeleton)
    anim_blueprint = tools.create_asset('ABP_Dummy', '/Game/Combat/Dummy', unreal.AnimBlueprint, factory)
assert anim_blueprint and anim_blueprint.get_editor_property('target_skeleton') == dummy_skeleton
assert unreal.AscendMeleeEditorLibrary.ensure_montage_slot(anim_blueprint, 'HitReactionSlot')
unreal.BlueprintEditorLibrary.compile_blueprint(anim_blueprint)

montage_path = '/Game/Combat/Dummy/AM_Dummy_Hit'
hit_montage = unreal.load_asset(montage_path)
if not hit_montage:
    factory = unreal.AnimMontageFactory()
    factory.set_editor_property('source_animation', hit_sequence)
    factory.set_editor_property('target_skeleton', dummy_skeleton)
    hit_montage = tools.create_asset('AM_Dummy_Hit', '/Game/Combat/Dummy', unreal.AnimMontage, factory)
assert hit_montage and hit_montage.get_editor_property('skeleton') == dummy_skeleton
assert unreal.AscendMeleeEditorLibrary.set_montage_slot(hit_montage, 'HitReactionSlot')
assert unreal.AscendMeleeEditorLibrary.set_impact_fx_timing(hit_montage, 0.09, 0.12)
for prop, seconds in [('blend_in', 0.05), ('blend_out', 0.10)]:
    blend = hit_montage.get_editor_property(prop)
    blend.set_editor_property('blend_time', seconds)
    hit_montage.set_editor_property(prop, blend)
profile.set_editor_property('hit_montage', hit_montage)

dummy_mesh_component = dummy.get_component_by_class(unreal.SkeletalMeshComponent)
dummy_mesh_component.set_editor_property('skeletal_mesh_asset', dummy_mesh)
dummy_mesh_component.set_editor_property('anim_class', anim_blueprint.generated_class())
# The imported mesh is ~208 cm tall and ~142 cm wide. Cover its head and
# outstretched silhouette so visible hits still reach the training target.
capsule = dummy.get_component_by_class(unreal.CapsuleComponent)
capsule.set_capsule_size(72, 104)
dummy_mesh_component.set_editor_property('relative_location', unreal.Vector(0, 0, -capsule.get_editor_property('capsule_half_height')))
dummy_mesh_component.set_editor_property('relative_rotation', unreal.Rotator(0, 0, 0))
dummy_mesh_component.set_editor_property('relative_scale3d', unreal.Vector(1, 1, 1))
material_path = '/Game/Combat/Dummy/MI_Dummy_Toon'
dummy_material = unreal.load_asset(material_path)
if not dummy_material:
    dummy_material = library.duplicate_asset(
        '/Game/ArtAsset/Character/Monster/T3/Elemental_Dragon/Materials/Toon/MI_El_Toon_Grass',
        material_path)
assert dummy_material
diffuse = unreal.load_asset(visual_root + '/Mn_Scarecrow_02_D')
assert diffuse
unreal.MaterialEditingLibrary.set_material_instance_texture_parameter_value(dummy_material, 'Diffuse', diffuse)
assert unreal.MaterialEditingLibrary.get_material_instance_texture_parameter_value(dummy_material, 'Diffuse') == diffuse
dummy_mesh_component.set_editor_property('override_materials', [])
dummy_mesh_component.set_material(0, dummy_material)
unreal.BlueprintEditorLibrary.compile_blueprint(bp)
for asset in [dummy_skeleton, anim_blueprint, hit_montage, dummy_material, profile, bp]:
    assert library.save_loaded_asset(asset, only_if_is_dirty=False)
assert dummy_mesh_component.get_editor_property('skeletal_mesh_asset') == dummy_mesh
assert profile.get_editor_property('hit_montage') == hit_montage
unreal.log('DUMMY_ENEMY_SETUP_COMPLETE ' + path)
