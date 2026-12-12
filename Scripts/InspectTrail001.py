import unreal
root = '/Game/TrailMaster/Particle/Trail/Trail_001-010/Trail_001'
print('CONVERTER_AVAILABLE', hasattr(unreal, 'FXConverterUtilitiesLibrary'))
for name in ('P_Particle_001', 'P_Trail_001'):
    path = root + '/' + name
    obj = unreal.load_asset(path)
    assert obj, path
    print('TRAIL_ASSET', path, obj.get_class().get_name())
    if isinstance(obj, unreal.ParticleSystem):
        fx = unreal.FXConverterUtilitiesLibrary
        for emitter in fx.get_cascade_system_emitters(obj):
            lod = fx.get_cascade_emitter_lod_level(emitter, 0)
            print('EMITTER', emitter.get_name(), 'TYPE', fx.get_lod_level_type_data_module(lod))
            print('MODULES', [m.get_class().get_name() for m in fx.get_lod_level_modules(lod) if m])
            spawn = fx.get_lod_level_spawn_module(lod)
            print('ENABLED', fx.get_lod_level_is_enabled(lod), 'SPAWN', fx.get_particle_module_spawn_props(spawn))
