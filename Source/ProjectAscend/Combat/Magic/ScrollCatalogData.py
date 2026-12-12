"""Authored 70-scroll prototype catalog; plain Python, independent of Unreal.

The original five spells retain their IDs and initial tuning. Additional entries
are gameplay proposals for this prototype, not edits to the world handbook.
Percent bonuses use percentage points (2 == 2%); attack_speed is additive (0.02).
Setup applies explicitly versioned mechanic upgrades once, preserving later DA tuning.
"""

ELEMENTS = ("WIND", "WATER", "EARTH", "THUNDER", "FIRE")
TINTS = {
    "WIND": (0.25, 0.90, 0.62, 1.0), "WATER": (0.18, 0.62, 1.0, 1.0),
    "EARTH": (0.82, 0.58, 0.20, 1.0), "THUNDER": (0.68, 0.42, 1.0, 1.0),
    "FIRE": (1.0, 0.28, 0.08, 1.0),
}
BONUS_LABELS = {
    "max_health": ("最大生命", "+", ""),
    "max_mana": ("最大元素值", "+", ""),
    "damage": ("普通攻击伤害属性", "+", ""),
    "attack_speed": ("攻击速度属性（基准 1.0）", "+", ""),
    "spell_power_percent": ("卷轴伤害", "+", "%"),
    "spell_cost_percent": ("卷轴元素消耗", "−", "%"),
    "spell_cooldown_percent": ("卷轴独立冷却", "−", "%"),
    "projectile_speed_percent": ("卷轴弹速", "+", "%"),
    "spell_range_percent": ("卷轴射程", "+", "%"),
    "spell_radius_percent": ("卷轴半径", "+", "%"),
    "healing_percent": ("治疗卷轴回复量", "+", "%"),
}


def _asset_name(spell_id):
    return "DA_Scroll_" + "".join(part.title() for part in spell_id.split("-"))


def _active(spell_id, name, element, execution, description, inscription,
            cost, cooldown, power, reach, radius, speed=1800.0,
            pierce=False, returns=False, arc=0.0, tint=None,
            projectile_count=1, projectile_spread=0.0, pulse_offset=0.0):
    return dict(asset=_asset_name(spell_id), spell_id=spell_id, display_name=name,
                element=element, execution=execution, description=description,
                inscription=inscription, energy_cost=float(cost), cooldown_seconds=float(cooldown),
                power=float(power), range=float(reach), radius=float(radius),
                projectile_speed=float(speed), pierce_enemies=pierce,
                returns_to_caster=returns, arc_width=float(arc),
                projectile_count=projectile_count, projectile_spread_degrees=float(projectile_spread),
                pulse_forward_offset=float(pulse_offset),
                global_cooldown_seconds=0.2, can_interrupt_light_attack=True,
                tint=tint or TINTS[element], icon_element=element.title())


def _passive(spell_id, name, element, inscription, **bonuses):
    effects = []
    for field, value in bonuses.items():
        label, sign, suffix = BONUS_LABELS[field]
        effects.append(f"{label} {sign}{value:g}{suffix}")
    return dict(asset=_asset_name(spell_id), spell_id=spell_id, display_name=name,
                element=element, execution="PASSIVE", description="装备时：" + "；".join(effects) + "。",
                inscription=inscription, passive_bonuses=bonuses,
                tint=TINTS[element], icon_element=element.title())


LEGACY_SCROLLS = [
    # WIND: three actives, seven small passives.
    _active("returning-windblade", "回旋风刃", "WIND", "PROJECTILE",
            "风刃沿弧线飞出，再折返施法者；往返各可命中一次。",
            "“那天我第一次用它取回了断桥下的晾衣绳。”——旧档案室边注",
            8, 3, 8, 1200, 28, 1500, pierce=True, returns=True, arc=180),
    _active("thread-wind", "针风", "WIND", "PROJECTILE",
            "射出一缕细而快的直线风弹，命中首个敌人或障碍后消散。",
            "“替母亲穿针时，我才知道轻一点也能很准。”", 4, 1.4, 5, 2000, 12, 2600),
    _active("valley-gust", "谷风环", "WIND", "PULSE",
            "以自身为中心释放一次风系范围伤害。",
            "“晒谷场起风时，大家先按住帽子，再一起笑。”", 9, 4, 12, 360, 360),
    _passive("reed-breath", "芦息", "WIND", "“吹笛前留一口气，下一句就不慌。”", spell_cost_percent=2),
    _passive("kite-thread", "纸鸢线", "WIND", "“孩子把线放长了一点，纸鸢越过了旧屋顶。”", spell_range_percent=3.5, projectile_speed_percent=1.5),
    _passive("quick-knot", "快结", "WIND", "“打了十年的包袱结，手终于记住了。”", attack_speed=0.02),
    _passive("porch-chime", "檐铃", "WIND", "“铃响两遍，就该把茶从火上拿下来。”", spell_cooldown_percent=2.5),
    _passive("air-pocket", "风囊", "WIND", "“旧皮囊补好以后，还能多装一小口风。”", max_mana=3, spell_range_percent=1.5),
    _passive("sail-stitch", "帆线", "WIND", "“一针紧，一针松，补过的帆又走了一季。”", max_health=4, projectile_speed_percent=2.5),
    _passive("wind-lens", "风镜", "WIND", "“擦亮镜片，远山也像刚洗过一样。”", spell_power_percent=1.5, spell_radius_percent=2),
    # WATER: healing is an immediate self-heal, not regeneration or a shield.
    _active("water-bead", "清泉珠", "WATER", "PROJECTILE",
            "发射一枚直线水弹，命中首个敌人或障碍后消散。",
            "“泉边的孩子比赛掷石，赢的人负责提水。”", 6, 2.6, 11, 1700, 25, 1600),
    _active("tide-pulse", "浅潮环", "WATER", "PULSE",
            "向周围释放一次水系范围伤害。",
            "“晚潮只到脚踝，祖父说今天适合捡贝壳。”", 10, 4.6, 15, 430, 430),
    _active("wellspring-sip", "泉饮", "WATER", "HEAL",
            "立即回复自身生命，不能超过最大生命。",
            "“上路前喝一口，记得把水瓢留给后面的人。”", 10, 8, 18, 300, 20),
    _passive("river-cup", "溪杯", "WATER", "“杯口虽缺了一角，盛水还是刚刚好。”", max_mana=3),
    _passive("linen-dressing", "洗布", "WATER", "“布在溪里洗净，晒干了才好收进药箱。”", healing_percent=4, max_health=2),
    _passive("dew-account", "露账", "WATER", "“菜畦用过几桶水，老人每天都记着。”", spell_cost_percent=2.5),
    _passive("deep-breath", "潭息", "WATER", "“潜下去捞碗之前，先在岸上坐稳。”", max_health=6, max_mana=1),
    _passive("rain-marks", "雨刻", "WATER", "“窗沿又多一道水印，药草该翻面了。”", spell_cooldown_percent=2, healing_percent=1),
    _passive("ferry-lamp", "渡灯", "WATER", "“灯往外挪半尺，夜归的人就看得清码头。”", spell_radius_percent=3, spell_range_percent=1.5),
    _passive("smooth-stone", "水磨石", "WATER", "“磨刀石不用新，泡过水才趁手。”", damage=0.4, attack_speed=0.01),
    # EARTH.
    _active("earth-shock", "震地", "EARTH", "PULSE",
            "以自身为中心释放近域土系冲击。",
            "“脚下的岩层记得每一位下行者，不必急着回答它。”", 12, 5, 20, 420, 420),
    _active("flint-shard", "燧石钉", "EARTH", "PROJECTILE",
            "发射一枚较慢的土系石弹，命中首个敌人或障碍后消散。",
            "“石匠把边角料留下，说总有用得上的一天。”", 9, 3.8, 20, 1600, 26, 1200),
    _active("gravel-circle", "碎砾环", "EARTH", "PULSE",
            "以自身为中心释放一次小范围土系伤害。",
            "“院里的碎石扫成一圈，明早还要铺路。”", 7, 2.8, 11, 300, 300),
    _passive("pebble-pouch", "石袋", "EARTH", "“袋底那颗圆石，是出门时从院里捡的。”", max_health=7),
    _passive("clay-flask", "陶壶", "EARTH", "“粗陶壶装满后，走到山口还剩半壶。”", max_mana=2, spell_cost_percent=1.5),
    _passive("mason-grip", "石匠握", "EARTH", "“握锤的地方被磨亮了，换个人一眼就知道。”", damage=0.7),
    _passive("terrace-step", "梯田步", "EARTH", "“种完这行就歇一会儿，别踩坏旁边的苗。”", attack_speed=0.015, max_health=3),
    _passive("shale-ring", "页岩圈", "EARTH", "“孩子用扁石围好花坛，留了一个浇水口。”", spell_radius_percent=4),
    _passive("kiln-notes", "窑记", "EARTH", "“这一窑多烧了半刻，碗沿的颜色正合适。”", spell_power_percent=2.5, spell_cooldown_percent=1),
    _passive("cairn-watch", "石堆望", "EARTH", "“路口再添一块石头，后来的人就少绕一段。”", spell_range_percent=3, healing_percent=2),
    # THUNDER.
    _active("thunder-lance", "雷矛", "THUNDER", "PROJECTILE",
            "快速射出一束直线雷矛，贯穿路径上的敌人。",
            "“等守门者收起长枪，再让雷光穿过那道空隙。”", 10, 4.5, 16, 2400, 18, 3600, pierce=True),
    _active("static-burst", "静电环", "THUNDER", "PULSE",
            "向周围释放一次雷系范围伤害。",
            "“毛毯晾干以后，抖一抖总会响两声。”", 11, 4, 17, 360, 360),
    _active("flying-spark", "飞电珠", "THUNDER", "PROJECTILE",
            "射出一枚快速直线雷弹，贯穿沿途敌人。",
            "“修灯的人把最后一段铜线捋直，街口便亮了。”", 7, 2.4, 10, 1500, 14, 3000, pierce=True),
    _passive("copper-link", "铜扣", "THUNDER", "“扣好袖口，修东西时就不会挂住边角。”", attack_speed=0.02),
    _passive("storm-meter", "听雷尺", "THUNDER", "“听见雷声才收衣服，总是慢半步。”", spell_cooldown_percent=3),
    _passive("wire-reel", "铜线轴", "THUNDER", "“线绕得整齐，下次开工就省些手忙脚乱。”", projectile_speed_percent=4, spell_range_percent=1),
    _passive("lamp-charge", "灯芯电", "THUNDER", "“铺子打烊了，桌上还留着一盏小灯。”", max_mana=2, spell_power_percent=1.5),
    _passive("bell-rhythm", "钟拍", "THUNDER", "“修钟师轻敲两下，学徒就知道该递哪把钳子。”", damage=0.4, spell_cooldown_percent=1.5),
    _passive("dry-gloves", "干手套", "THUNDER", "“雨天回来，先把手套摊在窗台上。”", spell_cost_percent=2, spell_radius_percent=1),
    _passive("night-signal", "夜哨", "THUNDER", "“轮到我值夜了，你把热汤喝完再睡。”", max_health=4, healing_percent=2),
    # FIRE.
    _active("ember-star", "烬星弹", "FIRE", "PROJECTILE",
            "向前发射一枚火系魔弹，击中敌人或障碍后消散。",
            "“火不只用来照亮旅站，也能替同行的人打开一条路。”", 6, 2.2, 12, 1800, 24, 1900),
    _active("flame-ring", "焰环", "FIRE", "PULSE",
            "向周围释放一次近身火焰冲击，独立结算火系伤害。",
            "“身后的同伴正在过桥。这一次，我留在这里。”", 15, 6, 24, 520, 520,
            tint=(1.0, 0.42, 0.08, 1.0)),
    _active("hearth-spark", "炉芯弹", "FIRE", "PROJECTILE",
            "发射一枚较慢的大火弹，命中首个敌人或障碍后消散。",
            "“炉里留一块红炭，明早生火就不费事。”", 12, 5, 28, 1400, 38, 1200),
    _passive("ember-pocket", "炭兜", "FIRE", "“口袋缝厚一点，带给隔壁的炭就不会凉得太快。”", spell_power_percent=2),
    _passive("cook-grip", "厨者握", "FIRE", "“切过一冬的菜，旧刀也能握得很稳。”", damage=0.6),
    _passive("warm-wrap", "暖围", "FIRE", "“围巾捂热再递过去，比多说两句有用。”", max_health=5, healing_percent=1.5),
    _passive("coal-measure", "炭量", "FIRE", "“这顿饭只添一勺炭，剩下的留到夜里。”", spell_cost_percent=2, max_mana=1),
    _passive("bellows-bell", "风箱铃", "FIRE", "“师傅拉风箱，学徒跟着铃声翻饼。”", attack_speed=0.01, projectile_speed_percent=2),
    _passive("ash-outline", "灰线", "FIRE", "“地上画个灰圈，孩子们就知道别靠近炉边。”", spell_radius_percent=2.5, spell_cooldown_percent=1),
    _passive("kiln-eye", "窑眼", "FIRE", "“从小孔里看火色，是祖母教的第一件事。”", spell_range_percent=2, spell_power_percent=1.5),
]

# Append new definitions instead of inserting into the original reward ordering.
# Power is per projectile; EnergyCost and cooldown are paid once for the whole fan.
ADDITIONAL_ACTIVES = [
    _active("wind-shear-fan", "剪风扇", "WIND", "PROJECTILE",
            "同时射出三枚贯穿风刃，向左右展开；每枚独立命中沿途敌人。",
            "“裁帆时三道剪口要齐，撑开才接得住风。”",
            11, 3.8, 7, 1400, 15, 2300, pierce=True, projectile_count=3, projectile_spread=36),
    _active("wind-pressure-field", "风压阵", "WIND", "PULSE",
            "在朝向前方的地面释放一次风系范围冲击；无法抵达的落点不能施放。",
            "“把晾席压平，风就从边缘绕过去了。”",
            13, 5, 21, 1000, 300, pulse_offset=650),
    _active("shattered-rain", "碎雨", "WATER", "PROJECTILE",
            "同时射出五枚窄角散开的水弹；每枚命中首个敌人或障碍后消散。",
            "“水从破壶嘴分成几股，正好浇满一排新苗。”",
            12, 3.8, 4, 1500, 12, 2100, projectile_count=5, projectile_spread=24),
    _active("surging-tide", "涌潮", "WATER", "PULSE",
            "在朝向前方的地面涌起一次水系范围冲击；无法抵达的落点不能施放。",
            "“渡口涨水时，记得把踏板往高处搬一格。”",
            14, 5.2, 24, 950, 350, pulse_offset=600),
    _active("gravel-fan", "砾石扇", "EARTH", "PROJECTILE",
            "同时射出五枚短程碎石；每枚命中首个敌人或障碍后消散，近处可命中多枚。",
            "“筛过的碎石撒开一层，雨天走路就不滑了。”",
            15, 5, 7, 900, 22, 1350, projectile_count=5, projectile_spread=50),
    _active("rock-collapse", "崩岩", "EARTH", "PULSE",
            "在朝向前方的地面引发一次强力土系冲击；无法抵达的落点不能施放。",
            "“挪开这块旧石基，明天便能再添一级台阶。”",
            18, 7, 36, 900, 330, pulse_offset=600),
    _active("forked-lightning", "叉电", "THUNDER", "PROJECTILE",
            "同时射出三束分叉雷电；每束独立贯穿沿途敌人。",
            "“铜线分成三路，巷口的灯终于能一起亮了。”",
            14, 4.8, 9, 2000, 14, 3400, pierce=True, projectile_count=3, projectile_spread=30),
    _active("thunder-strike", "落雷", "THUNDER", "PULSE",
            "在朝向前方的小片地面落下一次高伤雷击；无法抵达的落点不能施放。",
            "“修钟前先听清那一声，落锤才不会偏。”",
            18, 6, 38, 1200, 200, pulse_offset=900),
    _active("flowing-fire-fan", "流火扇", "FIRE", "PROJECTILE",
            "同时射出五枚扇形火弹；每枚命中首个敌人或障碍后消散。",
            "“把炉里的炭拨匀，整张烤盘便都暖了。”",
            15, 4.5, 6, 1300, 18, 1900, projectile_count=5, projectile_spread=44),
    _active("flame-eruption", "炎爆", "FIRE", "PULSE",
            "在朝向前方的地面引爆一次大范围火焰；无法抵达的落点不能施放。",
            "“开窑时退后半步，热浪过了再搬第一只碗。”",
            20, 7, 40, 1100, 360, pulse_offset=750),
]
SCROLLS = LEGACY_SCROLLS + ADDITIONAL_ACTIVES

# Each affinity starts with one active and no passive. The runtime initializes
# each element's own slot 1; this shared catalog never starts a mixed loadout.
DEFAULT_STARTER_SLOTS = ()
STARTER_ACTIVE_IDS = ("returning-windblade", "water-bead", "flint-shard", "thunder-lance", "ember-star")
STARTER_PASSIVE_IDS = ()
STARTER_IDS = STARTER_ACTIVE_IDS
PROGRESSION_DEFAULTS = dict(max_level=20, base_experience_to_level=100, experience_per_level=50,
                            normal_experience=20, elite_experience=60, boss_experience=200,
                            normal_drop_chance=0.08, elite_drop_chance=0.25, boss_drop_chance=0.75)
# Level is only drop-pool eligibility. The runtime must receive a real drop before
# learning a non-starter; no level-up or completed-run callback grants the pool.
ACTIVE_DROP_LEVELS = (2, 4, 6, 8)
PASSIVE_DROP_LEVELS = (1, 2, 3, 4, 5, 6, 7)
for _element in ELEMENTS:
    _actives = [scroll for scroll in SCROLLS if scroll["element"] == _element
                and scroll["execution"] != "PASSIVE" and scroll["spell_id"] not in STARTER_IDS]
    _passives = [scroll for scroll in SCROLLS if scroll["element"] == _element and scroll["execution"] == "PASSIVE"]
    for _scroll, _level in zip(_actives, ACTIVE_DROP_LEVELS):
        _scroll.update(required_level=_level, drop_weight=1.0)
    for _scroll, _level in zip(_passives, PASSIVE_DROP_LEVELS):
        _scroll.update(required_level=_level, drop_weight=2.0)
for _scroll in SCROLLS:
    if _scroll["spell_id"] in STARTER_IDS:
        _scroll.update(required_level=1, drop_weight=1.0)

# Retain the previous completion graph for interpreting old saves only.
COMPLETION_REWARDS = {count: [] for count in range(1, 5)}
for _element in ELEMENTS:
    _active_ids = [scroll["spell_id"] for scroll in SCROLLS
                   if scroll["element"] == _element and scroll["execution"] != "PASSIVE"
                   and scroll["spell_id"] not in STARTER_IDS]
    _passive_ids = [scroll["spell_id"] for scroll in SCROLLS
                    if scroll["element"] == _element and scroll["execution"] == "PASSIVE"]
    for _index, _active_id in enumerate(_active_ids):
        COMPLETION_REWARDS[_index + 1].append(_active_id)
        COMPLETION_REWARDS[_index + 1].extend(_passive_ids[_index * 2:(_index + 1) * 2])

# Historical discovery placements are retained for compatibility and reference.
# Progression gameplay ignores these rewards, including old saved flags.
LEGACY_STARTER_SLOTS = ("returning-windblade", "ember-star", "thunder-lance")
LEGACY_STARTER_PASSIVE_IDS = ("reed-breath", "river-cup", "pebble-pouch", "copper-link", "ember-pocket")
LEGACY_STARTER_IDS = LEGACY_STARTER_SLOTS + ("water-bead", "flint-shard") + LEGACY_STARTER_PASSIVE_IDS
LEGACY_DISCOVERY_REWARDS = {
    "CloudOverlook": "earth-shock", "WindwayWest": "earth-shock",
    "OldLift": "flame-ring", "SkyCitySideHall": "flame-ring",
}
# Keep the original discovery locations when promoting water/earth spells to
# starters: remove those two from the old distribution instead of reshuffling it.
# Existing catalog bundles are merged, so their former rewards remain harmless.
_discovery_ids = [scroll["spell_id"] for scroll in LEGACY_SCROLLS
                  if scroll["spell_id"] not in LEGACY_STARTER_SLOTS + LEGACY_STARTER_PASSIVE_IDS]
DISCOVERY_BUNDLES = {
    point: [spell_id for spell_id in _discovery_ids[index::4] if spell_id not in LEGACY_STARTER_IDS]
    for index, point in enumerate(LEGACY_DISCOVERY_REWARDS)
}
ADDITIONAL_DISCOVERY_BUNDLES = {
    "CloudOverlook": ["wind-shear-fan", "shattered-rain", "forked-lightning"],
    "WindwayWest": ["wind-pressure-field", "surging-tide", "gravel-fan"],
    "OldLift": ["rock-collapse", "flowing-fire-fan"],
    "SkyCitySideHall": ["thunder-strike", "flame-eruption"],
}
for _point, _new_ids in ADDITIONAL_DISCOVERY_BUNDLES.items():
    DISCOVERY_BUNDLES[_point].extend(_new_ids)


# Revision one changes only explicitly listed fields, once per canonical asset.
MECHANICS_UPGRADES = {
    "thread-wind": dict(radial_velocity=220., stagger_seconds=.18, description="细风击中首个敌人，造成伤害并短暂击退。"),
    "valley-gust": dict(radial_velocity=650., stagger_seconds=.35, description="向外吹散周围敌人，造成伤害并击退；适合脱离包围。"),
    "wind-pressure-field": dict(pulse_count=4, pulse_interval=.65, radial_velocity=-260., stagger_seconds=.15, power=6., description="前方形成风压涡，立即及每0.65秒聚拢敌人并造成6点伤害，共4次。"),
    "wind-shear-fan": dict(radial_velocity=160., stagger_seconds=.12, description="扇形风刃切开阵形；每枚命中时轻微推开敌人。"),
    "water-bead": dict(drain_fraction=.3, description="水珠命中首个敌人，将实际扣除生命的30%回复给自身。"),
    "tide-pulse": dict(area_healing=6., description="近身潮环伤害周围敌人，同时回复自身6点生命。"),
    "shattered-rain": dict(drain_fraction=.15, description="扇形水珠逐枚命中，每枚将实际扣除生命的15%回复给自身。"),
    "surging-tide": dict(pulse_count=3, pulse_interval=.8, power=8., drain_fraction=.2, description="前方固定区域立即及每0.8秒涌起潮水，共3次、每次8点伤害；实际扣血的20%回复自身。"),
    "flint-shard": dict(stagger_seconds=.35, description="沉重石钉命中首个敌人，造成伤害并使其硬直0.35秒。"),
    "earth-shock": dict(initial_delay=.35, stagger_seconds=.6, description="脚下预兆0.35秒后震地，伤害周围敌人并造成0.6秒硬直。"),
    "gravel-circle": dict(radial_velocity=180., stagger_seconds=.2, description="碎砾环推开近身敌人，造成伤害及0.2秒硬直。"),
    "gravel-fan": dict(stagger_seconds=.12, description="散射五枚碎石，每枚造成伤害和0.12秒硬直；适合贴近截击。"),
    "rock-collapse": dict(initial_delay=.65, stagger_seconds=.8, power=45., description="前方地面预兆0.65秒后崩塌，造成45点伤害和0.8秒硬直。"),
    "static-burst": dict(stagger_seconds=.45, description="放电打断周围敌人，造成伤害及0.45秒麻痹硬直。"),
    "flying-spark": dict(chain_targets=2, pierce_enemies=False, description="雷珠命中首个敌人后跳向450范围内最多两个不同敌人；每跳伤害保留75%，不会穿墙。"),
    "forked-lightning": dict(stagger_seconds=.15, description="三束贯穿电流分别伤害沿途敌人，造成0.15秒麻痹硬直。"),
    "thunder-strike": dict(initial_delay=.25, stagger_seconds=.8, description="前方雷印预兆0.25秒后落雷，造成伤害并麻痹0.8秒。"),
    "flame-ring": dict(pulse_count=4, pulse_interval=.75, power=7., description="在施法位置留下焰环，立即及每0.75秒灼烧范围内敌人7点，共4次；离开火圈可躲避。"),
    "hearth-spark": dict(execution="PULSE", initial_delay=1.1, radius=260., power=45., description="在脚下埋下炉芯，1.1秒后爆燃，造成45点范围伤害；放下后可立即移动。"),
    "flame-eruption": dict(initial_delay=.6, pulse_count=3, pulse_interval=.7, power=16., description="前方火印预兆0.6秒后喷发，共3次、间隔0.7秒，每次造成16点伤害。"),
}
for _scroll in SCROLLS:
    _scroll.update(MECHANICS_UPGRADES.get(_scroll["spell_id"], {}))
    if _scroll["execution"] != "PASSIVE":
        _scroll["mechanics_revision"] = 1

def _mechanical(spell_id, name, element, level, cost, cooldown, power, radius, description, **mechanics):
    execution = mechanics.pop("execution", "PULSE")
    result = _active(spell_id, name, element, execution, description,
                     "“把元素的性情读懂，再让它为旅途出力。”", cost, cooldown, power, 1800, radius)
    result.update(required_level=level, drop_weight=1., mechanics_revision=1, **mechanics)
    return result

MECHANICAL_ACTIVES = [
    _mechanical("gathering-vortex", "聚风眼", "WIND", 10, 20, 10, 4, 420,
        "前方600处固定风眼，立即及每0.5秒牵引范围内敌人，共6次、每次4点伤害；聚怪后可接其他技能。",
        pulse_forward_offset=600., pulse_count=6, pulse_interval=.5, radial_velocity=-350., stagger_seconds=.12),
    _mechanical("gale-ram", "破阵长风", "WIND", 12, 18, 7, 26, 55,
        "射出贯穿长风，沿途敌人各受26点伤害并被强力击退；用于推散阵形。",
        execution="PROJECTILE", pierce_enemies=True, projectile_speed=2200., radial_velocity=850., stagger_seconds=.4),
    _mechanical("restoring-spring", "回生泉", "WATER", 10, 22, 14, 1, 340,
        "脚下留下泉域，立即及每秒回复域内的自己6点生命，共6次；离开范围便停止获得治疗，不伤害敌人。",
        pulse_count=6, pulse_interval=1., area_healing=6., area_deals_damage=False),
    _mechanical("siphon-current", "汲命水线", "WATER", 12, 20, 9, 24, 28,
        "贯穿水线伤害沿途敌人，将每次实际扣血的60%转为自身生命；空放不回血。",
        execution="PROJECTILE", pierce_enemies=True, drain_fraction=.6, projectile_speed=1900.),
    _mechanical("mountain-verdict", "山岳重锤", "EARTH", 10, 25, 12, 65, 500,
        "施法位置预兆1秒后落下重锤，造成65点范围伤害和1.2秒硬直；可提前离开预兆区。",
        initial_delay=1., stagger_seconds=1.2),
    _mechanical("fault-aftershock", "断层余震", "EARTH", 12, 24, 11, 16, 300,
        "前方650处预兆0.4秒后发生3次余震，间隔0.9秒，每次16点伤害和0.35秒硬直。",
        pulse_forward_offset=650., initial_delay=.4, pulse_count=3, pulse_interval=.9, stagger_seconds=.35),
    _mechanical("cinder-ground", "焦土", "FIRE", 10, 24, 12, 9, 440,
        "前方650处留下焦土，立即及每秒灼烧9点，共7次；只有留在区域中的敌人才会持续受伤。",
        pulse_forward_offset=650., pulse_count=7, pulse_interval=1.),
    _mechanical("solar-fuse", "焚日火种", "FIRE", 12, 30, 13, 85, 320,
        "前方800处埋入火种，预兆1.5秒后一次爆发85点伤害；需要预判或配合控制留住目标。",
        pulse_forward_offset=800., initial_delay=1.5),
    _mechanical("storm-chain", "雷链", "THUNDER", 10, 24, 9, 30, 20,
        "雷球首击30点，随后在550范围内跳向最多4个不同敌人；每跳保留80%伤害，命中麻痹0.2秒，不穿墙。",
        execution="PROJECTILE", projectile_speed=3200., chain_targets=4, chain_radius=550., chain_falloff=.8, stagger_seconds=.2),
    _mechanical("thunder-prison", "雷狱", "THUNDER", 12, 26, 12, 18, 330,
        "前方700处预兆0.3秒后落下3轮雷击，间隔1秒，每轮18点伤害和0.4秒麻痹；两轮间可脱离。",
        pulse_forward_offset=700., initial_delay=.3, pulse_count=3, pulse_interval=1., stagger_seconds=.4),
]
SCROLLS += MECHANICAL_ACTIVES

def validate_catalog_data():
    """Fail before editor mutations if authored defaults or acquisition are invalid."""
    from math import isfinite
    ids = [scroll["spell_id"] for scroll in SCROLLS]
    assert len(ids) == len(set(ids)) == 70
    assert len({scroll["asset"] for scroll in SCROLLS}) == 70
    assert len(LEGACY_SCROLLS) == 50 and len(ADDITIONAL_ACTIVES) == 10
    for element in ELEMENTS:
        entries = [scroll for scroll in SCROLLS if scroll["element"] == element]
        assert len(entries) == 14, element
        assert sum(scroll["execution"] != "PASSIVE" for scroll in entries) == 7, element
        assert sum(scroll["execution"] == "PASSIVE" for scroll in entries) == 7, element
        assert sum(scroll.get("projectile_count", 1) > 1 for scroll in entries) == 1, element
        assert sum(scroll.get("pulse_forward_offset", 0) > 0 for scroll in entries) >= 1, element
        assert sorted(scroll["required_level"] for scroll in entries if scroll["execution"] != "PASSIVE") == [1, *ACTIVE_DROP_LEVELS, 10, 12]
        assert sorted(scroll["required_level"] for scroll in entries if scroll["execution"] == "PASSIVE") == list(PASSIVE_DROP_LEVELS)
    for scroll in SCROLLS:
        assert scroll["execution"] in ("PROJECTILE", "PULSE", "HEAL", "PASSIVE")
        assert scroll["display_name"] and scroll["description"] and scroll["inscription"]
        assert isinstance(scroll["required_level"], int) and 1 <= scroll["required_level"] <= PROGRESSION_DEFAULTS["max_level"]
        assert isfinite(scroll["drop_weight"]) and scroll["drop_weight"] > 0, scroll["spell_id"]
        assert scroll["drop_weight"] == (2.0 if scroll["execution"] == "PASSIVE" else 1.0)
        if scroll["execution"] == "PASSIVE":
            bonuses = scroll["passive_bonuses"]
            assert bonuses and set(bonuses) <= set(BONUS_LABELS), scroll["spell_id"]
            assert all(isfinite(value) and value > 0 for value in bonuses.values()), scroll["spell_id"]
        else:
            assert all(isfinite(scroll[field]) and scroll[field] > 0 for field in
                       ("energy_cost", "cooldown_seconds", "power", "range", "radius", "projectile_speed")), scroll["spell_id"]
            count, spread = scroll["projectile_count"], scroll["projectile_spread_degrees"]
            offset = scroll["pulse_forward_offset"]
            assert isinstance(count, int) and 1 <= count <= 7, scroll["spell_id"]
            assert isfinite(spread) and 0 <= spread <= 90, scroll["spell_id"]
            assert isfinite(offset) and 0 <= offset <= scroll["range"], scroll["spell_id"]
            assert count == 1 or (scroll["execution"] == "PROJECTILE" and spread > 0), scroll["spell_id"]
            assert offset == 0 or scroll["execution"] == "PULSE", scroll["spell_id"]
    for scroll in SCROLLS:
        assert 1 <= scroll.get("pulse_count", 1) <= 12
        assert .1 <= scroll.get("pulse_interval", .75) <= 10
        assert 0 <= scroll.get("initial_delay", 0) <= 10
        assert 0 <= scroll.get("stagger_seconds", 0) <= 2
        assert 0 <= scroll.get("drain_fraction", 0) <= 1
        assert 0 <= scroll.get("chain_targets", 0) <= 6
        if scroll.get("radial_velocity", 0): assert scroll.get("stagger_seconds", 0) > 0
        if scroll.get("chain_targets", 0): assert scroll["execution"] == "PROJECTILE"
        if scroll.get("pulse_count", 1) > 1 or scroll.get("initial_delay", 0): assert scroll["execution"] == "PULSE"
        if not scroll.get("area_deals_damage", True): assert scroll.get("area_healing", 0) > 0
    by_id = {scroll["spell_id"]: scroll for scroll in SCROLLS}
    assert len(STARTER_IDS) == len(set(STARTER_IDS)) == 5
    assert all(by_id[key]["execution"] != "PASSIVE" for key in STARTER_ACTIVE_IDS)
    assert {by_id[key]["element"] for key in STARTER_ACTIVE_IDS} == set(ELEMENTS)
    assert not STARTER_PASSIVE_IDS and not DEFAULT_STARTER_SLOTS
    assert all(by_id[key]["required_level"] == 1 for key in STARTER_IDS)
    assert all(scroll["required_level"] == 6 for scroll in SCROLLS if scroll.get("projectile_count", 1) > 1)
    assert all(scroll["required_level"] == 8 for scroll in ADDITIONAL_ACTIVES if scroll.get("pulse_forward_offset", 0) > 0)
    reward_ids = [key for reward in COMPLETION_REWARDS.values() for key in reward]
    assert len(reward_ids) == len(set(reward_ids)) == 55
    assert set(STARTER_IDS) | set(reward_ids) == set(ids) - {x["spell_id"] for x in MECHANICAL_ACTIVES} and not set(STARTER_IDS) & set(reward_ids)
    cumulative = set(STARTER_IDS)
    cumulative_counts = [len(cumulative)]
    for required, reward in COMPLETION_REWARDS.items():
        assert required in (1, 2, 3, 4)
        for element in ELEMENTS:
            element_ids = [key for key in reward if by_id[key]["element"] == element]
            assert sum(by_id[key]["execution"] != "PASSIVE" for key in element_ids) == 1, (required, element)
            assert sum(by_id[key]["execution"] == "PASSIVE" for key in element_ids) == (2 if required < 4 else 1), (required, element)
            if required == 3:
                assert any(by_id[key].get("projectile_count", 1) > 1 for key in element_ids), element
            if required == 4:
                assert any(by_id[key].get("pulse_forward_offset", 0) > 0 for key in element_ids), element
        cumulative.update(reward)
        cumulative_counts.append(len(cumulative))
    assert cumulative_counts == [5, 20, 35, 50, 60]
    discovered = [key for bundle in DISCOVERY_BUNDLES.values() for key in bundle]
    assert len(discovered) == len(set(discovered)) == 50
    assert set(LEGACY_STARTER_IDS) | set(discovered) == set(ids) - {x["spell_id"] for x in MECHANICAL_ACTIVES}
    assert not set(LEGACY_STARTER_IDS) & set(discovered)
    additional_ids = {scroll["spell_id"] for scroll in ADDITIONAL_ACTIVES}
    assert additional_ids == {key for bundle in ADDITIONAL_DISCOVERY_BUNDLES.values() for key in bundle}
    for index, point in enumerate(LEGACY_DISCOVERY_REWARDS):
        old_ids = [spell_id for spell_id in _discovery_ids[index::4] if spell_id not in LEGACY_STARTER_IDS]
        assert DISCOVERY_BUNDLES[point] == old_ids + ADDITIONAL_DISCOVERY_BUNDLES[point], point
    return {"total": 70, "active": 35, "passive": 35, "starters": len(STARTER_IDS),
            "required_level_counts": {level: sum(scroll["required_level"] == level for scroll in SCROLLS) for level in range(1, 13)},
            "eligible_nonstarter_counts": {level: sum(scroll["required_level"] <= level and scroll["spell_id"] not in STARTER_IDS
                                                      for scroll in SCROLLS) for level in range(1, 13)},
            "progression_defaults": PROGRESSION_DEFAULTS,
            "completion_reward_counts": {count: len(reward) for count, reward in COMPLETION_REWARDS.items()},
            "cumulative_unlock_counts": cumulative_counts,
            "legacy_discovery_counts": {point: len(bundle) for point, bundle in DISCOVERY_BUNDLES.items()}}


if __name__ == "__main__":
    import json
    print(json.dumps(validate_catalog_data(), ensure_ascii=False, indent=2))
