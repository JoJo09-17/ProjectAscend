"""Read-only check of the elemental energy wiring: profile, orb class, blueprint flags."""
import unreal

PROFILE_PATH = '/Game/Combat/Energy/DA_EnergyDrop'
profile = unreal.load_asset(PROFILE_PATH)
assert profile, 'energy profile'
report = {'profile': profile.get_path_name()}

report['orbs_per_kill'] = profile.get_editor_property('orbs_per_kill')
report['energy_per_orb'] = profile.get_editor_property('energy_per_orb')
report['absorb_radius'] = profile.get_editor_property('absorb_radius')
report['absorb_pull_speed'] = profile.get_editor_property('absorb_pull_speed')
report['orb_material'] = profile.get_editor_property('orb_material').get_name() if profile.get_editor_property('orb_material') else None
assert profile.get_editor_property('orbs_per_kill') >= 1, 'a kill must drop something'
assert profile.get_editor_property('energy_per_orb') > 0, 'an orb must carry energy'
assert profile.get_editor_property('absorb_radius') > 0, 'the absorb needs a radius'
assert profile.get_editor_property('orb_material'), 'the orb needs its glow material'

# The gauge behind the blue bar starts empty.
defaults = unreal.get_default_object(unreal.AscendAttributeSet)
report['mana_default'] = defaults.get_editor_property('mana').get_editor_property('base_value')
assert report['mana_default'] == 0.0, report['mana_default']

# The value the running game actually uses comes from the player ability set, which initializes
# Mana at spawn: an empty gauge there is what makes absorbing the only way to fill the blue bar.
ability_set = unreal.load_asset('/Game/Blueprints/AbilitySystem/AbilitySets/AbilitySet_Player')
assert ability_set, 'player ability set'
mana_initializers = [entry for entry in ability_set.get_editor_property('granted_attribute_initializers')
                     if entry.get_editor_property('attribute_tag').get_editor_property('tag_name') == 'Attribute.Mana']
assert len(mana_initializers) == 1, len(mana_initializers)
report['mana_initializer'] = mana_initializers[0].get_editor_property('base_value')
assert report['mana_initializer'] == 0.0, report['mana_initializer']

BLUEPRINTS = ['/Game/Blueprints/BP_AscendEnemy', '/Game/Blueprints/AI/BP_Archer', '/Game/Blueprints/AI/BP_Saber',
              '/Game/Blueprints/BP_AscendPlayerCharacter', '/Game/Blueprints/BP_AscendFighter']
for path in BLUEPRINTS:
    blueprint = unreal.load_asset(path)
    if not blueprint:
        report[path] = 'missing'
        continue
    cdo = unreal.get_default_object(blueprint.generated_class())
    energy = cdo.get_component_by_class(unreal.AscendEnergyComponent)
    if not energy:
        report[path] = 'no energy component'
        continue
    report[path] = 'drops={} absorbs={} profile={}'.format(
        energy.get_editor_property('drops_energy_on_death'),
        energy.get_editor_property('can_absorb_energy'),
        energy.get_editor_property('energy_profile').get_name() if energy.get_editor_property('energy_profile') else None)

# Whoever can be spawned as an enemy must drop, whoever the player possesses must absorb.
for path, expect_drop, expect_absorb in (('/Game/Blueprints/BP_AscendEnemy', True, False),
                                         ('/Game/Blueprints/BP_AscendPlayerCharacter', False, True),
                                         ('/Game/Blueprints/BP_AscendFighter', False, True)):
    blueprint = unreal.load_asset(path)
    cdo = unreal.get_default_object(blueprint.generated_class())
    energy = cdo.get_component_by_class(unreal.AscendEnergyComponent)
    assert energy, path
    assert energy.get_editor_property('drops_energy_on_death') == expect_drop, path
    assert energy.get_editor_property('can_absorb_energy') == expect_absorb, path
    assert energy.get_editor_property('energy_profile') == profile, path

for key, value in report.items():
    print('{}={}'.format(key, value))
unreal.log('ELEMENTAL_ENERGY_VERIFIED')
