import unreal
p=unreal.load_asset('/Game/Combat/ElementalDragon/DA_ElementalDragon')
m=p.get_editor_property('hit_reaction_material')
print('HIT_MATERIAL',m.get_path_name(),m.get_editor_property('duration'),m.get_editor_property('playback'))
print('REACTION_INTERVAL',p.get_editor_property('hit_reaction_min_interval'))
print('SAMPLES',[(t,m.evaluate_scalar_parameter('RimIntensity',t)) for t in [0,.05,.1,.15,.2,.3]])
