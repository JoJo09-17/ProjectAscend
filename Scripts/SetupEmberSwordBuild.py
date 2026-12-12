"""Install the first build without replacing a profession/element's other builds or authored tuning.

Run through RunEditorPython.py after compiling. Existing assets are preserved on subsequent runs.
"""
import json
from pathlib import Path
import unreal

L = unreal.EditorAssetLibrary
E = unreal.MaterialEditingLibrary
tools = unreal.AssetToolsHelpers.get_asset_tools()
ROOT = '/Game/Roguelike'
BASE = ROOT + '/Saber/Fire/EmberSword'
assert not unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).is_in_play_in_editor()


def asset(path, cls):
    if L.does_asset_exist(path):
        loaded = unreal.load_asset(path)
        assert isinstance(loaded, cls), path
        return loaded, False
    factory = unreal.DataAssetFactory()
    factory.set_editor_property('data_asset_class', cls)
    folder, name = path.rsplit('/', 1)
    created = tools.create_asset(name, folder, cls, factory)
    assert created, path
    return created, True


def save(obj):
    assert L.save_loaded_asset(obj, only_if_is_dirty=False), obj.get_path_name()


mat_path = BASE + '/M_EmberBurst'
material = unreal.load_asset(mat_path) if L.does_asset_exist(mat_path) else None
if material is None:
    material = tools.create_asset('M_EmberBurst', BASE, unreal.Material, unreal.MaterialFactoryNew())
    material.set_editor_property('blend_mode', unreal.BlendMode.BLEND_TRANSLUCENT)
    material.set_editor_property('shading_model', unreal.MaterialShadingModel.MSM_UNLIT)
    material.set_editor_property('two_sided', True)
    uv = E.create_material_expression(material, unreal.MaterialExpressionTextureCoordinate, -600, 0)
    age = E.create_material_expression(material, unreal.MaterialExpressionScalarParameter, -600, 180)
    age.set_editor_property('parameter_name', 'Age')
    age.set_editor_property('default_value', 0.)
    opacity = E.create_material_expression(material, unreal.MaterialExpressionCustom, -300, 0)
    opacity.set_editor_property('output_type', unreal.CustomMaterialOutputType.CMOT_FLOAT1)
    inputs = []
    for name in ('UV', 'Age'):
        entry = unreal.CustomInput()
        entry.set_editor_property('input_name', name)
        inputs.append(entry)
    opacity.set_editor_property('inputs', inputs)
    opacity.set_editor_property('code', '''float2 p=(UV-.5)*2;
float r=length(p); float a=atan2(p.y,p.x);
float rim=exp(-80*pow(r-.62-.08*sin(a*9+Age*12),2));
float core=exp(-r*r*14)*(1-Age);
return saturate((rim+core)*pow(saturate(1-Age),1.6));''')
    assert E.connect_material_expressions(uv, '', opacity, 'UV')
    assert E.connect_material_expressions(age, '', opacity, 'Age')
    color = E.create_material_expression(material, unreal.MaterialExpressionConstant3Vector, -200, 300)
    color.set_editor_property('constant', unreal.LinearColor(12., 1.8, .08, 1.))
    assert E.connect_material_property(opacity, '', unreal.MaterialProperty.MP_OPACITY)
    assert E.connect_material_property(color, '', unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    E.recompile_material(material)
    save(material)


# Parameter values are totals at rank 1 / rank 2. Core and rewards can be tuned independently.
specs = [
    ('Sparks', '飞火', 'Spread', 'SpreadTargets', (1, 2),
     '轻击每个伤害窗口首次叠层时，给附近1个其他敌人叠1层余烬。',
     '轻击每个伤害窗口首次叠层时，给附近2个其他敌人叠1层余烬。'),
    ('LongEmbers', '余烬长留', 'Spread', 'DurationBonus', (3, 6),
     '余烬持续时间从6秒延长至9秒；每次叠层刷新。', '余烬持续时间从6秒延长至12秒；每次叠层刷新。'),
    ('FinalBrand', '终段烙印', 'Spread', 'FinisherStacks', (1, 2),
     '普通轻击连段末击额外叠1层余烬。', '普通轻击连段末击额外叠2层余烬。'),
    ('Inheritance', '薪火相传', 'Spread', 'KillTransferTargets', (1, 2),
     '击杀带余烬的敌人，将其余烬转移给附近1个敌人。', '击杀带余烬的敌人，将其余烬转移给附近2个敌人。'),
    ('DeepMelt', '深熔', 'Blast', 'MaxStacksBonus', (2, 4),
     '余烬上限由5层提高至7层；引爆伤害仍按消耗层数计算。', '余烬上限由5层提高至9层；引爆伤害仍按消耗层数计算。'),
    ('Afterglow', '余火未熄', 'Blast', 'RetainedStacks', (1, 2),
     '引爆后，为存活的主目标重新留下1层余烬。', '引爆后，为存活的主目标重新留下2层余烬。'),
    ('Expansion', '爆燃扩张', 'Blast', 'RadiusBonus', (.25, .5),
     '余烬爆炸范围扩大25%。', '余烬爆炸范围扩大50%。'),
    ('Reflux', '炽热回流', 'Blast', 'EnergyRefund', (3, 5),
     '成功引爆回复3点元素力，同一次攻击最多回复一次。', '成功引爆回复5点元素力，同一次攻击最多回复一次。'),
    ('Spin', '旋焰', 'Skill', 'SpinStacks', (1, 2),
     '旋转技能每个有效伤害窗口给命中敌人叠1层余烬。', '旋转技能每个有效伤害窗口给命中敌人叠2层余烬。'),
    ('Iaido', '燎原居合', 'Skill', 'IaidoStacks', (2, 3),
     '居合命中给目标叠2层余烬，为后续重击作准备。', '居合命中给目标叠3层余烬，为后续重击作准备。'),
    ('Dodge', '焰步', 'Skill', 'DodgeStacks', (1, 2),
     '成功闪避后的2秒内，下一次轻击有效命中额外叠1层余烬。', '成功闪避后的2秒内，下一次轻击有效命中额外叠2层余烬。'),
    ('Ultimate', '焚锋', 'Skill', 'UltimateStacks', (3, 5),
     '大招命中先叠3层余烬，再消耗达到门槛的余烬引爆。', '大招命中先叠5层余烬，再消耗达到门槛的余烬引爆。'),
    ('CityBurn', '焚城', 'Spread', 'SeedBlast', (1, 1),
     '余烬爆炸将范围内存活敌人的余烬补至3层。需要后续攻击引爆，不自动连爆。', None),
    ('MoltenCore', '熔核', 'Blast', 'EchoBlast', (1, 1),
     '满层引爆0.4秒后，在原位置追加一次50%伤害的爆炸；追加爆炸不触发余烬效果。', None),
    ('FireCycle', '业火回环', 'Skill', 'SkillCycle', (1, 1),
     '引爆使旋转与居合剩余冷却缩短1秒，每次攻击一次；成功施放技能后强化下一次轻击，额外叠2层余烬。', None),
]
upgrades = []
for index, (suffix, title, branch, key, values, rank1, rank2) in enumerate(specs):
    upgrade, fresh = asset(BASE + '/Upgrades/DA_' + suffix, unreal.AscendBuildUpgrade)
    branch_title = {'Spread': '铺火', 'Blast': '爆发', 'Skill': '技艺'}[branch]
    prefix = '[' + branch_title + ('累计3级解锁质变' if index >= 12 else '') + '] '
    descriptions = [rank1] if rank2 is None else [rank1, rank2]
    if fresh:
        upgrade.set_editor_property('upgrade_id', 'Saber.Fire.EmberSword.' + suffix)
        upgrade.set_editor_property('display_name', title)
        upgrade.set_editor_property('description', prefix + rank1)
        upgrade.set_editor_property('rank_descriptions', [prefix + text for text in descriptions])
        upgrade.set_editor_property('branch', branch)
        upgrade.set_editor_property('capstone', index >= 12)
        upgrade.set_editor_property('max_rank', 1 if index >= 12 else 2)
        upgrade.set_editor_property('required_branch_ranks', 3 if index >= 12 else 0)
        upgrade.set_editor_property('parameters', {key: unreal.Vector2D(*values)})
        save(upgrade)
    elif [str(text) for text in upgrade.get_editor_property('rank_descriptions')] == descriptions:
        # Upgrade only the original unlabelled recipe; never overwrite hand-edited descriptions.
        upgrade.set_editor_property('description', prefix + rank1)
        upgrade.set_editor_property('rank_descriptions', [prefix + text for text in descriptions])
        save(upgrade)
    upgrades.append(upgrade)

build, fresh = asset(BASE + '/DA_EmberSword', unreal.AscendEmberBuildDefinition)
if fresh:
    build.set_editor_property('build_id', 'Saber.Fire.EmberSword')
    build.set_editor_property('display_name', '余烬剑')
    build.set_editor_property('description', '轻击叠余烬，重击消耗至少3层余烬引爆。每个敌人独立计层，最多5层，6秒不续消失。')
    build.set_editor_property('combat_style', unreal.AscendCombatProfileStyle.SABER)
    build.set_editor_property('element', unreal.AscendElement.FIRE)
    build.set_editor_property('upgrades', upgrades)
    build.set_editor_property('burst_material', material)
    save(build)
assert build.is_valid_definition()

catalog, _ = asset(ROOT + '/DA_BuildCatalog', unreal.AscendBuildCatalog)
entries = list(catalog.get_editor_property('builds'))
if build not in entries:
    entries.append(build)
    catalog.set_editor_property('builds', entries)
    save(catalog)

report = {'status': 'passed', 'build': build.get_path_name(), 'build_id': str(build.get_editor_property('build_id')),
          'catalog': catalog.get_path_name(), 'catalog_count': len(entries), 'upgrades': len(upgrades),
          'normal': 12, 'capstone': 3, 'existing_content_preserved': True}
target = Path(unreal.Paths.project_saved_dir()) / 'EmberSwordSetup.json'
target.write_text(json.dumps(report, ensure_ascii=False, indent=2), encoding='utf-8')
unreal.log('EMBER_SWORD_SETUP ' + json.dumps(report, ensure_ascii=False))
