"""Author the two fire scrolls and link existing elemental Niagara sources in UE."""
import unreal as u
base='/Game/Combat/Magic/'
lib=u.EditorAssetLibrary
catalog=u.load_asset(base+'DA_MagicScrollCatalog')
entries=list(catalog.get_editor_property('scrolls'))
blast=u.load_asset(base+'DA_Archer_BlastStep')
profile=blast.get_editor_property('ProjectileProfile')
writer=blast.get_editor_property('RetreatTrailFX')
ring=blast.get_editor_property('BlastImpactFX')
assert profile and writer and ring
def configure(asset, **params):
    for k,v in params.items(): asset.set_editor_property(k,v)
    assert asset.is_valid_definition(),asset
    assert lib.save_loaded_asset(asset,False)

for seed in [False,True]:
    path=base+('DA_Archer_Kindling' if seed else 'DA_Archer_FireThread')
    spell=u.load_asset(path) if lib.does_asset_exist(path) else lib.duplicate_asset(base+'DA_Archer_BlastStep',path)
    configure(spell,spell_id='archer-kindling' if seed else 'archer-fire-thread',
        display_name='火种箭' if seed else '火线箭',
        description='命中植入火种，持续灼烧。每秒向附近一个未点燃的敌人传递，最多点燃三人。' if seed else '射出地钉，横移牵动火线，首次扫过敌人时造成伤害并留印。5 秒内再按一次免费收线，引爆全部印记。',
        inscription='星火相续。' if seed else '引焰为弦，一收俱燃。',
        execution=u.AscendScrollExecution.PROJECTILE if seed else u.AscendScrollExecution.FIRE_THREAD,
        max_rank=1,kindling=seed,fire_seconds=4. if seed else 5.,pulse_interval=.65,spread_interval=1.,
        seed_limit=3,burn_power=5.,chain_radius=410.,final_explosion_power=29.,
        radius=21. if seed else 32.,pulse_forward_offset=0. if seed else 850.,power=14. if seed else 10.,
        energy_cost=17.,cooldown_seconds=7.,projectile_speed=1850.,range=1650.,arc_width=0.,
        projectile_spread_degrees=0.,stagger_seconds=0.,radial_velocity=0.,
        FireWriter=writer,IgnitionFX=None if seed else ring,BlastImpactFX=None,RetreatTrailFX=None)
    if spell not in entries: entries.append(spell)
catalog.set_editor_property('scrolls',entries)
assert catalog.is_valid_catalog() and lib.save_loaded_asset(catalog,False)
for name in ['DA_Scroll_FlowingFireFan','DA_Scroll_ShatteredRain']:
    configure(u.load_asset(base+name),ProjectileProfile=profile)
configure(u.load_asset(base+'DA_Scroll_CinderGround'),FieldNiagara=writer,FireWriter=writer)
print('NATIVE_ARROWS_READY',len(entries))
