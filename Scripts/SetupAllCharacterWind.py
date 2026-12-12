"""Bind motion wind to every project character Blueprint except Dummy.

Run with Scripts/RunEditorPython.py. Role DAs retain tuning on subsequent runs.
"""
import json
from pathlib import Path
import unreal

library = unreal.EditorAssetLibrary
tools = unreal.AssetToolsHelpers.get_asset_tools()
root = '/Game/Combat/Wind'
assert not unreal.EditorLevelLibrary.get_pie_worlds(False), 'End PIE before configuring character assets'


def asset(name, cls):
    loaded = unreal.load_asset(root + '/' + name)
    if loaded:
        assert isinstance(loaded, cls), name
        return loaded, False
    factory = unreal.DataAssetFactory()
    factory.set_editor_property('data_asset_class', cls)
    result = tools.create_asset(name, root, cls, factory)
    assert result, name
    return result, True


def point(bone, scale=1.0, radius=1.0, offset=None, weapon=False):
    source = unreal.AscendWindMotionSource()
    source.set_editor_property('bone', bone)
    source.set_editor_property('velocity_scale', scale)
    source.set_editor_property('radius_scale', radius)
    source.set_editor_property('use_weapon_transform', weapon)
    if offset is not None:
        source.set_editor_property('local_offset', offset)
    return source


common = unreal.load_asset(root + '/DA_CharacterMotionResponse')
assert common
responses = {'Humanoid': common, 'Saber': common, 'Archer': common, 'Fighter': common}
for role, radius, coupling in [('Emissary', 200.0, 12.0), ('Dragon', 240.0, 10.0)]:
    response, created = asset('DA_' + role + 'MotionResponse', unreal.AscendWindMotorProfile)
    if created:
        response.set_editor_property('motor_type', unreal.AscendWindMotorType.DIRECTIONAL)
        response.set_editor_property('shape', unreal.AscendWindMotorShape.SPHERE)
        response.set_editor_property('radius', radius)
        response.set_editor_property('edge_falloff', .5)
        response.set_editor_property('motion_velocity_scale', 1.0)
        response.set_editor_property('motion_response', coupling)
        assert library.save_loaded_asset(response, False)
    responses[role] = response

report = []
for path in sorted(library.list_assets('/Game/Blueprints', True, False)):
    if not path.rsplit('/', 1)[-1].startswith('BP_'):
        continue
    bp = unreal.load_asset(path)
    if not isinstance(bp, unreal.Blueprint) or not bp.generated_class():
        continue
    actor = unreal.get_default_object(bp.generated_class())
    if not isinstance(actor, unreal.AscendCharacterBase):
        continue
    wind = actor.get_component_by_class(unreal.AscendCharacterWindComponent)
    assert wind, path
    if isinstance(actor, unreal.AscendDummyEnemy):
        assert wind.get_editor_property('profile') is None, ('Dummy must remain excluded', path)
        report.append({'blueprint': path, 'excluded': True})
        continue
    existing = wind.get_editor_property('profile')
    if isinstance(actor, unreal.AscendPlayerCharacter) and existing and existing.get_editor_property('motion_sources'):
        selected = existing
        role = 'Player'
    else:
        melee = actor.get_component_by_class(unreal.AscendMeleeCombatComponent)
        combat = melee.get_editor_property('profile') if melee else None
        if isinstance(actor, unreal.AscendElementalDragon):
            role = 'Dragon'
            sources = [point('Pelvis', .7, 1.4)]
        elif isinstance(actor, unreal.AscendElementalEmissary):
            role = 'Emissary'
            sources = [point('HipMid', .6, 1.2)]
        else:
            style = combat.get_editor_property('combat_style') if combat else None
            role = ('Saber' if style == unreal.AscendCombatProfileStyle.SABER else
                    'Archer' if style == unreal.AscendCombatProfileStyle.ARCHER else
                    'Fighter' if style == unreal.AscendCombatProfileStyle.FIGHTER else 'Humanoid')
            sources = [point('pelvis', .6, 1.2)]
        selected, created = asset('DA_' + role + 'WindOutput', unreal.AscendCharacterWindProfile)
        if created:
            selected.set_editor_property('enabled', True)
            selected.set_editor_property('default_motor', responses[role])
            selected.set_editor_property('motion_sources', sources)
            selected.set_editor_property('strength_scale', 1.5 if role in ('Saber', 'Fighter', 'Dragon') else 1.2)
            selected.set_editor_property('minimum_speed', 60.0)
            selected.set_editor_property('maximum_sample_delta_time', .25)
            if role == 'Dragon':
                selected.set_editor_property('teleport_reset_distance', 600.0)
            assert library.save_loaded_asset(selected, False)
        if existing != selected:
            wind.set_editor_property('profile', selected)
            unreal.BlueprintEditorLibrary.compile_blueprint(bp)
            assert library.save_loaded_asset(bp, False)
    # Validate actual skeleton names before declaring an asset configured.
    mesh = actor.get_component_by_class(unreal.SkeletalMeshComponent)
    for source in selected.get_editor_property('motion_sources'):
        if not source.get_editor_property('use_weapon_transform'):
            assert mesh.does_socket_exist(source.get_editor_property('bone')), (path, source.get_editor_property('bone'))
    row = {'blueprint': path, 'role': role, 'profile': selected.get_path_name(),
           'sources': len(selected.get_editor_property('motion_sources'))}
    report.append(row)
    print('ALL_CHARACTER_WIND_BOUND', bp.get_name(), role, row['sources'], selected.get_name())

assert sum(bool(r.get('excluded')) for r in report) == 1, report
assert sum(not r.get('excluded') for r in report) == 16, report
Path(unreal.Paths.project_saved_dir(), 'AllCharacterWindSetup.json').write_text(json.dumps(report, indent=2))
print('ALL_CHARACTER_WIND_SETUP_PASS', 16, 'Dummy excluded')
