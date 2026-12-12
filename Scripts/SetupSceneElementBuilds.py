"""Install scene-fed Saber builds and their recipes without overwriting authored DA tuning.

Run through RunEditorPython.py after compiling. Existing builds and catalog entries are retained.
"""
import json
from pathlib import Path
import unreal

L = unreal.EditorAssetLibrary
M = unreal.MaterialEditingLibrary
TOOLS = unreal.AssetToolsHelpers.get_asset_tools()
ROOT = '/Game/Roguelike'
LEVELS = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
assert not LEVELS.is_in_play_in_editor()


def asset(path, cls):
    if L.does_asset_exist(path):
        loaded = unreal.load_asset(path)
        assert isinstance(loaded, cls), path
        return loaded, False
    factory = unreal.DataAssetFactory()
    factory.set_editor_property('data_asset_class', cls)
    folder, name = path.rsplit('/', 1)
    created = TOOLS.create_asset(name, folder, cls, factory)
    assert created, path
    return created, True


def save(obj):
    assert L.save_loaded_asset(obj, only_if_is_dirty=False), obj.get_path_name()


def element_material(folder, name, color):
    path = folder + '/' + name
    if L.does_asset_exist(path):
        return unreal.load_asset(path)
    material = TOOLS.create_asset(name, folder, unreal.Material, unreal.MaterialFactoryNew())
    material.set_editor_property('blend_mode', unreal.BlendMode.BLEND_TRANSLUCENT)
    material.set_editor_property('shading_model', unreal.MaterialShadingModel.MSM_UNLIT)
    material.set_editor_property('two_sided', True)
    uv = M.create_material_expression(material, unreal.MaterialExpressionTextureCoordinate, -650, 0)
    age = M.create_material_expression(material, unreal.MaterialExpressionScalarParameter, -650, 160)
    age.set_editor_property('parameter_name', 'Age')
    age.set_editor_property('default_value', 0.)
    opacity = M.create_material_expression(material, unreal.MaterialExpressionCustom, -350, 0)
    opacity.set_editor_property('output_type', unreal.CustomMaterialOutputType.CMOT_FLOAT1)
    inputs = []
    for name in ('UV', 'Age'):
        entry = unreal.CustomInput()
        entry.set_editor_property('input_name', name)
        inputs.append(entry)
    opacity.set_editor_property('inputs', inputs)
    opacity.set_editor_property('code', '''float2 p=(UV-.5)*2;
float r=length(p); float rim=exp(-60*pow(r-.68,2));
float core=exp(-r*r*7)*.3;
return saturate((rim+core)*pow(saturate(1-Age),1.4));''')
    assert M.connect_material_expressions(uv, '', opacity, 'UV')
    assert M.connect_material_expressions(age, '', opacity, 'Age')
    emission = M.create_material_expression(material, unreal.MaterialExpressionConstant3Vector, -350, 260)
    emission.set_editor_property('constant', unreal.LinearColor(*color, 1.))
    assert M.connect_material_property(opacity, '', unreal.MaterialProperty.MP_OPACITY)
    assert M.connect_material_property(emission, '', unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    M.recompile_material(material)
    save(material)
    return material


# (title, branch, parameter, rank-one/two total, rank-one/two descriptions).
# The last three entries in each build are capstones and require three acquired branch ranks.
CONTENT = {
    'Wind': ('GaleSword', '御风剑', 'GaleSword', unreal.AscendElement.WIND, (.08, 5., 3.5),
             '按住LT从场景风源聚风；携风移动蓄势，重击消耗风势与风放出剑风，技能形成风袭与风眼。', [
        ('聚风行囊', 'Momentum', 'GaleCapacityBonus', (4, 8), '随身风容量增加4。', '随身风容量增加8。'),
        ('顺风蓄势', 'Momentum', 'GaleChargeRateBonus', (.3, .6), '携风移动的风势积累效率提高30%。', '携风移动的风势积累效率提高60%。'),
        ('余风不散', 'Momentum', 'GaleDecayReduction', (.3, .6), '停步后风势衰减降低30%。', '停步后风势衰减降低60%。'),
        ('踏风', 'Momentum', 'GaleDodgeCharge', (15, 30), '携风成功闪避额外获得15风势。', '携风成功闪避额外获得30风势。'),
        ('锐风', 'Blade', 'GaleDamageBonus', (.25, .5), '剑风伤害提高25%。', '剑风伤害提高50%。'),
        ('阔刃', 'Blade', 'GaleWidthBonus', (.25, .5), '剑风宽度扩大25%。', '剑风宽度扩大50%。'),
        ('穿云', 'Blade', 'GalePierceBonus', (1, 2), '每道剑风额外穿透1个敌人。', '每道剑风额外穿透2个敌人。'),
        ('回风', 'Blade', 'GaleHitRefund', (.25, .5), '每道剑风首次命中回收0.25单位风。', '每道剑风首次命中回收0.5单位风。'),
        ('风袭居合', 'Control', 'GaleIaidoBonus', (.3, .6), '居合风袭伤害提高30%。', '居合风袭伤害提高60%。'),
        ('风域', 'Control', 'GaleSkillRadiusBonus', (.2, .4), '风技能作用范围扩大20%。', '风技能作用范围扩大40%。'),
        ('劲风', 'Control', 'GalePushBonus', (.25, .5), '风击退强度提高25%。', '风击退强度提高50%。'),
        ('旋势', 'Control', 'GaleSkillCharge', (15, 30), '风技能成功激发后获得15风势。', '风技能成功激发后获得30风势。'),
        ('长风不息', 'Momentum', 'GaleMaxMomentumBonus', (50, 50), '最大风势增加50，并进一步提高移动蓄势效率。', None),
        ('交错风刃', 'Blade', 'GaleCrosswind', (1, 1), '重击追加两道斜向剑风，同次消耗，不重复付费。', None),
        ('风眼', 'Control', 'GaleVortex', (1, 1), '旋转形成持续吸引附近敌人的风眼。', None),
    ]),
    'Thunder': ('ConduitSword', '引雷剑', 'ConduitSword', unreal.AscendElement.THUNDER, (4., .16, 8.),
                '按住LT聚集场景电荷；轻击以电荷标记导体，重击释放雷链，潮湿目标与水域参与导电。', [
        ('蓄电', 'Charge', 'ConduitCapacityBonus', (4, 8), '随身电荷容量增加4。', '随身电荷容量增加8。'),
        ('持久导印', 'Charge', 'ConduitMarkDurationBonus', (2, 4), '导电标记持续时间延长2秒。', '导电标记持续时间延长4秒。'),
        ('深导', 'Charge', 'ConduitMarkStackBonus', (1, 2), '导电标记层数上限增加1层，层数提高雷链伤害。', '导电标记层数上限增加2层，层数提高雷链伤害。'),
        ('低耗回路', 'Charge', 'ConduitCostReduction', (.5, 1), '重击雷链耗电减少0.5，最低消耗1。', '重击雷链耗电减少1，最低消耗1。'),
        ('强电弧', 'Chain', 'ConduitDamageBonus', (.25, .5), '雷链伤害提高25%。', '雷链伤害提高50%。'),
        ('长链', 'Chain', 'ConduitJumpBonus', (1, 2), '雷链额外跳跃1次。', '雷链额外跳跃2次。'),
        ('跨隙', 'Chain', 'ConduitRangeBonus', (.2, .4), '雷链跳跃距离扩大20%。', '雷链跳跃距离扩大40%。'),
        ('震麻', 'Chain', 'ConduitStunBonus', (.05, .1), '雷链短麻痹延长0.05秒。', '雷链短麻痹延长0.1秒。'),
        ('导电剑阵', 'Skill', 'ConduitSkillJumpBonus', (1, 2), '技能雷链额外跳跃1次。', '技能雷链额外跳跃2次。'),
        ('湿导', 'Skill', 'ConduitWetBonus', (.25, .5), '水域导电伤害提高25%。', '水域导电伤害提高50%。'),
        ('余电回收', 'Skill', 'ConduitHitRefund', (.1, .2), '每个被雷链命中的带电目标回收0.1电荷。', '每个被雷链命中的带电目标回收0.2电荷。'),
        ('通畅回路', 'Skill', 'ConduitSkillCostReduction', (.5, 1), '技能耗电减少0.5，最低消耗1。', '技能耗电减少1，最低消耗1。'),
        ('闭环', 'Charge', 'ConduitClosedLoop', (1, 1), '每次完整雷链返还本次耗电的30%。', None),
        ('分岔雷暴', 'Chain', 'ConduitStorm', (1, 1), '首次雷链从主目标分出第二条短链，敌人不会重复受击。', None),
        ('过载', 'Skill', 'ConduitOverload', (1, 1), '技能命中高层导电目标时追加一次小范围电爆，电爆不再触发雷链。', None),
    ]),
    'Water': ('TideSword', '回潮剑', 'TideSword', unreal.AscendElement.WATER, (.1, 2.5, 7.),
              '按住LT从真实水域聚水；轻击耗水挂湿，重击剑流返程回收，技能回流控场，地面水迹可重新聚集。', [
        ('蓄水', 'Reservoir', 'TideCapacityBonus', (4, 8), '携水容量增加4。', '携水容量增加8。'),
        ('润痕', 'Reservoir', 'TideWetDurationBonus', (2, 4), '挂湿持续时间延长2秒。', '挂湿持续时间延长4秒。'),
        ('回流水', 'Reservoir', 'TideRecoveryBonus', (.15, .3), '回流水可回收比例增加15个百分点。', '回流水可回收比例增加30个百分点。'),
        ('长流', 'Reservoir', 'TideWaterDurationBonus', (2, 4), '剑流水迹存续时间延长2秒。', '剑流水迹存续时间延长4秒。'),
        ('激流', 'Flow', 'TideDamageBonus', (.25, .5), '剑流水伤害提高25%。', '剑流水伤害提高50%。'),
        ('宽流', 'Flow', 'TideWidthBonus', (.25, .5), '水流宽度扩大25%。', '水流宽度扩大50%。'),
        ('强涌', 'Flow', 'TidePushBonus', (.25, .5), '水流推拉强度提高25%。', '水流推拉强度提高50%。'),
        ('溅湿', 'Flow', 'TideSplashBonus', (1, 2), '轻击可额外挂湿附近1个目标，仍实际耗水。', '轻击可额外挂湿附近2个目标，仍实际耗水。'),
        ('回流之域', 'Skill', 'TideSkillRadiusBonus', (.2, .4), '回流技能范围扩大20%。', '回流技能范围扩大40%。'),
        ('节流', 'Skill', 'TideSkillCostReduction', (.5, 1), '回流技能耗水减少0.5，最低消耗1。', '回流技能耗水减少1，最低消耗1。'),
        ('踏水回收', 'Skill', 'TideDodgeRecovery', (1, 2), '携水成功闪避回收附近水迹1单位。', '携水成功闪避回收附近水迹2单位。'),
        ('水压', 'Skill', 'TidePressureBonus', (.25, .5), '水流对已湿目标的伤害提高25%。', '水流对已湿目标的伤害提高50%。'),
        ('静水', 'Reservoir', 'TideStillWater', (1, 1), '回流后留下较持久的可抽取水迹，湿目标受到额外短硬直。', None),
        ('返潮', 'Flow', 'TideReturnWave', (1, 1), '重击水流返程可再次命中每个敌人一次，不再次耗水。', None),
        ('暗涌', 'Skill', 'TideUndertow', (1, 1), '回流技能将湿敌人向水域中心拉拢后再推出。', None),
    ]),
    'Earth': ('StoneSword', '御石剑', 'StoneSword', unreal.AscendElement.EARTH, (5., 1.9, .35),
              '普攻击碎场景岩块，按住LT聚集石片；最多携带6片，石片吸伤并可随重击投出。', [
        ('坚石', 'Guard', 'StoneDurabilityBonus', (5, 10), '每片护石耐久由20提高至25。', '每片护石耐久由20提高至30。'),
        ('致密', 'Guard', 'StoneBlockEfficiency', (.15, .3), '每点石片耐久额外吸收15%伤害。', '每点石片耐久额外吸收30%伤害。'),
        ('聚石护身', 'Guard', 'StoneGatherProtection', (.15, .3), '按住LT聚片时吸伤效率额外提高15%。', '按住LT聚片时吸伤效率额外提高30%。'),
        ('留石', 'Guard', 'StoneGuardReserve', (1, 2), '技能优先留下1片用于防御，重击仍可主动打出。', '技能优先留下2片用于防御，重击仍可主动打出。'),
        ('重砾', 'Projectile', 'StoneDamageBonus', (.25, .5), '投石伤害提高25%。', '投石伤害提高50%。'),
        ('疾石', 'Projectile', 'StoneSpeedBonus', (.2, .4), '石片飞行速度提高20%。', '石片飞行速度提高40%。'),
        ('贯石', 'Projectile', 'StonePierceBonus', (1, 2), '石片额外穿透1个敌人。', '石片额外穿透2个敌人。'),
        ('落石回收', 'Projectile', 'StoneHitReturn', (.25, .5), '命中投石回收25%所耗石片，累计满1片才入库。', '命中投石回收50%所耗石片，累计满1片才入库。'),
        ('山势', 'Skill', 'StoneSkillDamageBonus', (.25, .5), '技能投石伤害提高25%。', '技能投石伤害提高50%。'),
        ('叠石', 'Skill', 'StoneSkillCountBonus', (1, 2), '技能可额外投出1片，仍实际扣除库存。', '技能可额外投出2片，仍实际扣除库存。'),
        ('冲岩', 'Skill', 'StonePushBonus', (.25, .5), '投石击退强度提高25%。', '投石击退强度提高50%。'),
        ('碎岩', 'Skill', 'StoneShatterRadiusBonus', (.2, .4), '碎石溅射半径扩大20%。', '碎石溅射半径扩大40%。'),
        ('最后壁垒', 'Guard', 'StoneLastBastion', (1, 1), '最后一片吸收效率翻倍，破碎时释放不造成伤害的推退。', None),
        ('归石', 'Projectile', 'StoneReturning', (1, 1), '投石返还比例再增加50个百分点，最高返还100%。', None),
        ('群山齐射', 'Skill', 'StoneBarrage', (1, 1), '大招将所有可用石片扇形齐射，保留已选择的防御留片。', None),
    ]),
}

# Expose the runtime defaults in new definitions so designers can tune core rules in DA.
# Existing definitions are never rewritten by a repeat install.
RULES = {
    'Wind': dict(MaxMomentum=100., ChargePerMeter=8., MomentumDecay=8., VortexRadius=480.,
                 VortexPull=350., BladeDamage=18., BladeRadius=45., WindPush=300., BladeSpeed=1700.,
                 MomentumSpent=40., HeavyCost=2., DodgeMomentum=10., SkillCost=3., VortexDuration=3.),
    'Thunder': dict(MarkCost=1., MarkDuration=6., HeavyCost=2., SkillCost=4., ChainRadius=420.,
                    ChainDamage=16., ShockDuration=.08),
    'Water': dict(WetCost=1., WaterDuration=8., WetDuration=5., RecoveryFraction=.45, WaterDamage=18.,
                  WaterWidth=55., WaterSpeed=1400., WaterPush=450., HeavyCost=2., SkillCost=4., ReturnRadius=450.),
    'Earth': dict(ShardDurability=20., StoneDamage=22., StoneRadius=27., StoneSpeed=1600.,
                  StonePush=450., ShatterRadius=90.),
}


def install_builds(resource_profiles):
    built = []
    for element, (suffix, title, runtime, element_enum, color, core, specs) in CONTENT.items():
        folder = ROOT + '/Saber/' + element + '/' + suffix
        material = element_material(folder, 'M_' + suffix, color)
        upgrades = []
        for index, (name, branch, parameter, values, rank1, rank2) in enumerate(specs):
            capstone = index >= 12
            path = folder + '/Upgrades/DA_' + parameter
            upgrade, fresh = asset(path, unreal.AscendBuildUpgrade)
            if fresh:
                branch_name = {'Momentum': '蓄势', 'Blade': '剑风', 'Control': '御风', 'Charge': '蓄电', 'Chain': '雷链',
                               'Skill': '技艺', 'Reservoir': '蓄水', 'Flow': '剑流', 'Guard': '护卫', 'Projectile': '投石'}[branch]
                prefix = '[' + branch_name + ('累计3级解锁质变' if capstone else '') + '] '
                upgrade.set_editor_property('upgrade_id', 'Saber.' + element + '.' + suffix + '.' + parameter)
                upgrade.set_editor_property('display_name', name)
                upgrade.set_editor_property('description', prefix + rank1)
                upgrade.set_editor_property('rank_descriptions', [prefix + d for d in ([rank1] if capstone else [rank1, rank2])])
                upgrade.set_editor_property('branch', branch)
                upgrade.set_editor_property('capstone', capstone)
                upgrade.set_editor_property('max_rank', 1 if capstone else 2)
                upgrade.set_editor_property('required_branch_ranks', 3 if capstone else 0)
                upgrade.set_editor_property('parameters', {parameter: unreal.Vector2D(*values)})
                save(upgrade)
            upgrades.append(upgrade)
        build, fresh = asset(folder + '/DA_' + suffix, unreal.AscendSceneBuildDefinition)
        if fresh:
            build.set_editor_property('build_id', 'Saber.' + element + '.' + suffix)
            build.set_editor_property('display_name', title)
            build.set_editor_property('description', core)
            build.set_editor_property('combat_style', unreal.AscendCombatProfileStyle.SABER)
            build.set_editor_property('element', element_enum)
            build.set_editor_property('runtime_class', getattr(unreal, 'Ascend' + runtime + 'Runtime').static_class())
            build.set_editor_property('upgrades', upgrades)
            build.set_editor_property('presentation_material', material)
            build.set_editor_property('scene_resource_profile', resource_profiles[element])
            build.set_editor_property('rules', {'ProjectileRange': 1100., 'ContactWetDuration': 3., **RULES[element]})
            save(build)
        elif not build.get_editor_property('scene_resource_profile'):
            # Newly introduced optional integration only; never replace an existing authored profile.
            build.set_editor_property('scene_resource_profile', resource_profiles[element])
            save(build)
        assert build.is_valid_definition(), build.get_path_name()
        built.append(build)
    return built


def install_hub():
    world = unreal.EditorLoadingAndSavingUtils.load_map('/Game/Maps/StarterMap')
    assert world
    actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    crystals = [a for a in actors.get_all_level_actors() if isinstance(a, unreal.AscendElementCrystal)]
    fire = next((a for a in crystals if a.get_editor_property('element') == unreal.AscendElement.FIRE), None)
    origin = fire.get_actor_location() if fire else unreal.Vector(-220, -220, 0)
    offsets = {'Wind': -560, 'Thunder': -280, 'Water': 280, 'Earth': 560}
    result = []
    created_any = False
    for element, (_, _, _, value, _, _, _) in CONTENT.items():
        crystal = next((a for a in crystals if a.get_editor_property('element') == value), None)
        fresh = crystal is None
        if fresh:
            cls = unreal.load_class(None, '/Game/Blueprints/Elements/BP_ElementCrystal_' + element + '.BP_ElementCrystal_' + element + '_C')
            assert cls, element
            location = unreal.Vector(origin.x, origin.y + offsets[element], origin.z)
            crystal = actors.spawn_actor_from_class(cls, location, unreal.Rotator())
            assert crystal
            crystal.set_actor_label('Roguelike_' + element + 'Crystal')
            crystal.set_folder_path('Roguelike/Element Selection')
            created_any = True
        result.append({'element': element, 'created': fresh, 'actor': crystal.get_actor_label(),
                       'location': list(crystal.get_actor_location().to_tuple())})
    if created_any:
        assert unreal.EditorLoadingAndSavingUtils.save_map(world, '/Game/Maps/StarterMap')
    return result


def install_resource_profiles():
    profiles = {}
    elements = {'Wind': unreal.AscendElement.WIND, 'Thunder': unreal.AscendElement.THUNDER,
                'Water': unreal.AscendElement.WATER, 'Fire': unreal.AscendElement.FIRE, 'Earth': unreal.AscendElement.EARTH}
    # Physical skills keep their authored mappings/animation. The cheapest manufacture slot
    # varies by element, and every recipe is editable independently of its combat skill DA.
    cheap_slots = {'Wind': 1, 'Thunder': 2, 'Water': 1, 'Fire': 2, 'Earth': 3}
    for name, element in elements.items():
        profile, fresh = asset(ROOT + '/Elements/DA_Resources_' + name, unreal.AscendElementResourceProfile)
        if fresh:
            profile.set_editor_property('capacities', {value: (6. if value == unreal.AscendElement.EARTH else 12.) for value in elements.values()})
            profile.set_editor_property('gather_radius', 700.)
            profile.set_editor_property('gather_interval', .15)
            profile.set_editor_property('gather_units_per_second', 8.)
            profile.set_editor_property('max_scene_sources', 256)
            profile.set_editor_property('max_owned_sources', 8)
            order = [cheap_slots[name]] + [slot for slot in (1, 2, 3) if slot != cheap_slots[name]]
            recipes = []
            for rank, slot in enumerate(order):
                recipe = unreal.AscendElementManufactureRecipe()
                recipe.set_editor_property('element', element)
                recipe.set_editor_property('skill_slot', slot)
                recipe.set_editor_property('mana_cost', (10., 20., 30.)[rank])
                recipe.set_editor_property('units', (3., 5., 8.)[rank])
                recipe.set_editor_property('radius', (160., 220., 280.)[rank])
                recipe.set_editor_property('lifetime', 12.)
                recipe.set_editor_property('forward_distance', 180.)
                recipes.append(recipe)
            profile.set_editor_property('recipes', recipes)
            save(profile)
        profiles[name] = profile
    fire = unreal.load_asset(ROOT + '/Saber/Fire/EmberSword/DA_EmberSword')
    assert fire, 'Install SetupEmberSwordBuild.py first.'
    if not fire.get_editor_property('scene_resource_profile'):
        fire.set_editor_property('scene_resource_profile', profiles['Fire'])
        save(fire)
    return profiles


def install_keyboard_gather():
    context = unreal.load_asset('/Game/Input/IMC_Default')
    action = unreal.load_asset('/Game/Input/Actions/IA_GamepadAbsorbEnergy')
    assert context and action
    data = context.get_editor_property('default_key_mappings')
    mappings = list(data.get_editor_property('mappings'))
    key_name = lambda mapping: str(mapping.get_editor_property('key').get_editor_property('key_name'))
    existing = [key_name(m) for m in mappings if m.get_editor_property('action') == action
                and not key_name(m).startswith('Gamepad_')]
    if existing:
        return {'created': False, 'keyboard_keys': existing}
    occupied = {key_name(m) for m in mappings}
    key = next((candidate for candidate in ('F', 'C', 'V', 'G') if candidate not in occupied), None)
    assert key, 'No unused gather key among F/C/V/G; preserve existing mappings.'
    mapping = unreal.EnhancedActionKeyMapping()
    mapping.set_editor_property('action', action)
    input_key = unreal.Key()
    input_key.set_editor_property('key_name', key)
    mapping.set_editor_property('key', input_key)
    mappings.append(mapping)
    data.set_editor_property('mappings', mappings)
    context.set_editor_property('default_key_mappings', data)
    save(context)
    return {'created': True, 'keyboard_keys': [key], 'conflicting_mappings_removed': 0}


def install_fuel_material():
    path = ROOT + '/Elements/M_SceneFuel'
    if L.does_asset_exist(path):
        return unreal.load_asset(path)
    material = TOOLS.create_asset('M_SceneFuel', ROOT + '/Elements', unreal.Material, unreal.MaterialFactoryNew())
    color = M.create_material_expression(material, unreal.MaterialExpressionConstant3Vector)
    color.set_editor_property('constant', unreal.LinearColor(.12, .32, .035, 1.))
    assert M.connect_material_property(color, '', unreal.MaterialProperty.MP_BASE_COLOR)
    M.recompile_material(material)
    save(material)
    return material


def install_source_material():
    """Per-source MIDs write Color/Glow; this asset replaces the retired energy-orb material."""
    path = ROOT + '/Elements/M_SceneElementSource'
    if L.does_asset_exist(path):
        return unreal.load_asset(path)
    material = TOOLS.create_asset('M_SceneElementSource', ROOT + '/Elements', unreal.Material, unreal.MaterialFactoryNew())
    assert material
    material.set_editor_property('blend_mode', unreal.BlendMode.BLEND_OPAQUE)
    material.set_editor_property('shading_model', unreal.MaterialShadingModel.MSM_UNLIT)
    material.set_editor_property('two_sided', True)
    color = M.create_material_expression(material, unreal.MaterialExpressionVectorParameter, -500, 0)
    color.set_editor_property('parameter_name', 'Color')
    color.set_editor_property('default_value', unreal.LinearColor(1., 1., 1., 1.))
    glow = M.create_material_expression(material, unreal.MaterialExpressionScalarParameter, -500, 180)
    glow.set_editor_property('parameter_name', 'Glow')
    glow.set_editor_property('default_value', 3.)
    emission = M.create_material_expression(material, unreal.MaterialExpressionMultiply, -200, 0)
    assert M.connect_material_expressions(color, '', emission, 'A')
    assert M.connect_material_expressions(glow, '', emission, 'B')
    assert M.connect_material_property(emission, '', unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    M.recompile_material(material)
    save(material)
    return material


profiles = install_resource_profiles()
builds = install_builds(profiles)
catalog, _ = asset(ROOT + '/DA_BuildCatalog', unreal.AscendBuildCatalog)
entries = list(catalog.get_editor_property('builds'))
changed = False
for build in builds:
    if build not in entries:
        assert all(str(other.get_editor_property('build_id')) != str(build.get_editor_property('build_id')) for other in entries if other), build.get_path_name()
        entries.append(build)
        changed = True
if changed:
    catalog.set_editor_property('builds', entries)
    save(catalog)
install_fuel_material()
source_material = install_source_material()
gather_input = install_keyboard_gather()
hub = install_hub()
report = {'status': 'passed', 'builds': [build.get_path_name() for build in builds],
          'normal_upgrades': 48, 'capstones': 12, 'resource_profiles': [p.get_path_name() for p in profiles.values()],
          'catalog_count': len(entries), 'existing_content_preserved': True, 'hub': hub, 'gather_input': gather_input,
          'source_material': source_material.get_path_name(),
          'recipes': {name: [{'slot': r.get_editor_property('skill_slot'), 'mana': r.get_editor_property('mana_cost'),
                              'units': r.get_editor_property('units')} for r in p.get_editor_property('recipes')]
                      for name, p in profiles.items()}}
target = Path(unreal.Paths.project_saved_dir()) / 'SceneElementBuildsSetup.json'
target.write_text(json.dumps(report, ensure_ascii=False, indent=2), encoding='utf-8')
unreal.log('SCENE_ELEMENT_BUILDS_SETUP ' + json.dumps(report, ensure_ascii=False))
