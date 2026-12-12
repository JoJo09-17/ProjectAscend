"""Career overlay for the existing 70 stable spell IDs; ownership and drop levels do not change."""

def weapon(name, role, heavy, stage, power, description, **tuning):
    return dict(display_name=name, profession=role, execution='WEAPON_ATTACK', weapon_heavy=heavy,
        weapon_stage=stage, power=power, description=description,
        projectile_count=1, projectile_spread_degrees=0., pulse_forward_offset=0.,
        pulse_count=1, initial_delay=0., area_healing=0., area_deals_damage=True, chain_targets=0,
        drain_fraction=0., stagger_seconds=0., radial_velocity=0., **tuning)

# All damage occurs at the configured weapon/limb contacts, not an instant radial blast.
WEAPONS = {
    'valley-gust': weapon('回风旋踢','FIGHTER',True,2,24,'双脚旋踢命中后将敌人推开，创造重新贴身的空隙。'),
    'tide-pulse': weapon('汲流连拳','FIGHTER',False,1,11,'贴身连续两次拳击，每次命中回复实际伤害的30%；空挥不回血。'),
    'earth-shock': weapon('震岩破势踢','FIGHTER',True,0,30,'右脚重踢造成短暂顿帧、0.5秒硬直和击退；必须真正踢中目标。'),
    'static-burst': weapon('电弧寸拳','FIGHTER',False,0,9,'近身三次快速拳击，每次命中带0.12秒麻痹；闪避可立即取消剩余拳击。'),
    'flame-ring': weapon('焰心三连','FIGHTER',False,0,10,'近身打出三次炽热拳击；普通连招每推进一段，每拳伤害提高15%，施放时消耗连段。'),
    'gale-ram': weapon('崩岚重踢','FIGHTER',True,0,52,'蓄势重踢，命中将敌人强力踢退并硬直0.55秒；没有远程风弹，需贴身命中。'),
    'siphon-current': weapon('回潮夺息','FIGHTER',False,1,18,'近身两次重拳，每次回复实际伤害的40%；连续压制换取续航。'),
    'mountain-verdict': weapon('山岳落踵','FIGHTER',True,3,68,'翻身落踵，真实脚部接触造成强顿帧和0.7秒硬直；每段前置普通连招增伤15%。'),
    'solar-fuse': weapon('焚日崩拳','FIGHTER',False,2,62,'旋身蓄劲一拳；每段前置普通连招增伤20%，命中强烈顿帧并将敌人击退。'),
    'thunder-prison': weapon('雷狱锁拳','FIGHTER',False,0,19,'贴身三连拳，每拳短暂麻痹；用连打留住目标，闪避后不再产生后续伤害。'),
    'thread-wind': weapon('穿风连斩','SABER',False,0,16,'用真实剑刃连斩；前置普通连招每段增伤15%，命中轻微牵引敌人。'),
    'wind-pressure-field': weapon('压风横斩','SABER',True,0,35,'横向重斩击退近身敌人；前置普通连招每段增伤20%。'),
    'surging-tide': weapon('涌潮回刃','SABER',True,1,32,'借剑身的实际斩击范围扫过目标，回复实际伤害的25%；连段越完整，回刃越强。'),
    'gravel-circle': weapon('磐石断斩','SABER',True,0,34,'重剑破势，命中造成0.4秒硬直；前置普通连招每段增伤15%。'),
    'rock-collapse': weapon('崩岩终斩','SABER',True,2,42,'用重斩终结连段；前置普通连招每段增伤25%，命中带较强击退。'),
    'flying-spark': weapon('闪雷快斩','SABER',False,0,21,'快速剑击命中附带短麻痹；前置普通连招每段增伤15%。'),
    'thunder-strike': weapon('落雷断势','SABER',True,1,40,'以重斩截断敌人的动作，命中硬直0.55秒；前置连招每段增伤20%。'),
    'hearth-spark': weapon('炉火追斩','SABER',False,1,28,'以轻斩接续贴身攻势；前置普通连招每段增伤20%，命中带短暂硬直。'),
    'flame-eruption': weapon('炎锋终斩','SABER',True,2,45,'重斩命中释放强烈冲击反馈；前置普通连招每段增伤25%，将目标击退。'),
}
for key, row in WEAPONS.items():
    row.update(hit_feedback_scale=1.8 if row['profession']=='FIGHTER' else 1.25,
               hit_stop_seconds=.045 if row['profession']=='FIGHTER' else .02,
               contact_pulses=1, contact_interval=.14, combo_power_percent=15.)

UPDATES = {
    'valley-gust':dict(stagger_seconds=.3,radial_velocity=420.,combo_power_percent=0.),
    'tide-pulse':dict(contact_pulses=2,contact_interval=.22,drain_fraction=.3,combo_power_percent=0.,hit_stop_seconds=.02),
    'earth-shock':dict(stagger_seconds=.5,radial_velocity=450.,combo_power_percent=0.,hit_stop_seconds=.065),
    'static-burst':dict(contact_pulses=3,contact_interval=.12,stagger_seconds=.12,combo_power_percent=0.,hit_stop_seconds=.015),
    'flame-ring':dict(contact_pulses=3,contact_interval=.12,hit_stop_seconds=.02),
    'gale-ram':dict(stagger_seconds=.55,radial_velocity=850.,combo_power_percent=0.,hit_stop_seconds=.07),
    'siphon-current':dict(contact_pulses=2,contact_interval=.22,drain_fraction=.4,combo_power_percent=0.,hit_stop_seconds=.025),
    'mountain-verdict':dict(stagger_seconds=.7,radial_velocity=350.,hit_stop_seconds=.08,hit_feedback_scale=2.4),
    'solar-fuse':dict(combo_power_percent=20.,stagger_seconds=.5,radial_velocity=650.,hit_stop_seconds=.08,hit_feedback_scale=2.3),
    'thunder-prison':dict(contact_pulses=3,contact_interval=.12,stagger_seconds=.22,hit_stop_seconds=.02,combo_power_percent=0.),
    'thread-wind':dict(stagger_seconds=.1,radial_velocity=-120.),
    'wind-pressure-field':dict(stagger_seconds=.2,radial_velocity=350.,combo_power_percent=20.),
    'surging-tide':dict(drain_fraction=.25,combo_power_percent=20.),
    'gravel-circle':dict(stagger_seconds=.4,hit_stop_seconds=.035),
    'rock-collapse':dict(stagger_seconds=.45,radial_velocity=400.,combo_power_percent=25.),
    'flying-spark':dict(stagger_seconds=.2),
    'thunder-strike':dict(stagger_seconds=.55,combo_power_percent=20.),
    'hearth-spark':dict(stagger_seconds=.15,combo_power_percent=20.),
    'flame-eruption':dict(stagger_seconds=.3,radial_velocity=450.,combo_power_percent=25.),
}
for key, tuning in UPDATES.items(): WEAPONS[key].update(tuning)

ARCHERY = {
    'wind-shear-fan':'剪风穿箭', 'shattered-rain':'碎雨连矢', 'gravel-fan':'砾石散射',
    'forked-lightning':'叉电贯矢', 'flowing-fire-fan':'流火箭雨',
    'gathering-vortex':'聚风猎阵', 'fault-aftershock':'断层猎场',
    'cinder-ground':'焦土封路', 'storm-chain':'雷链跳矢',
}
# Survivability, resource efficiency and the five basic starter spells remain shared.
PASSIVES = {
    'kite-thread':'ARCHER', 'wind-lens':'ARCHER', 'rain-marks':'ARCHER', 'wire-reel':'ARCHER', 'kiln-eye':'ARCHER',
    'quick-knot':'FIGHTER', 'mason-grip':'FIGHTER', 'bell-rhythm':'FIGHTER', 'bellows-bell':'FIGHTER',
    'cook-grip':'SABER', 'copper-link':'SABER', 'shale-ring':'SABER', 'smooth-stone':'SABER', 'sail-stitch':'SABER',
}

def build_overrides(base):
    result={row['spell_id']:dict(profession='COMMON',profession_revision=1) for row in base}
    for key, values in WEAPONS.items(): result[key].update(values)
    for row in base:
        key=row['spell_id']
        if key in ARCHERY:
            result[key].update(profession='ARCHER',display_name=ARCHERY[key],
                description=row['description']+' 弓手专属：命中时与目标保持7米以上距离，伤害提高30%。',
                long_range_threshold=700.,long_range_power_percent=30.)
        if key in PASSIVES: result[key]['profession']=PASSIVES[key]
    assert set(WEAPONS)|set(ARCHERY)|set(PASSIVES) <= set(result)
    assert len(result)==70
    return result
