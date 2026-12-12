import unreal
actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem).get_all_level_actors()
for actor in actors:
    motors = actor.get_components_by_class(unreal.AscendWindMotorComponent)
    fx = [c for c in actor.get_components_by_class(unreal.NiagaraComponent)
          if c.get_asset() and c.get_asset().get_name() == 'NS_Fountain']
    if not motors and not fx:
        continue
    print('ACTOR', actor.get_actor_label(), actor.get_actor_location(), actor.get_actor_rotation())
    for motor in motors:
        print('MOTOR_POS', motor.get_world_location())
        for key in ('profile', 'enabled', 'motor_type', 'shape', 'radius', 'box_extent', 'strength', 'strength_scale', 'strength_curve'):
            print(key, motor.get_editor_property(key))
        profile = motor.get_editor_property('profile')
        if profile:
            for key in ('motor_type', 'shape', 'radius', 'box_extent', 'strength', 'edge_falloff', 'strength_curve'):
                print('PROFILE', key, profile.get_editor_property(key))
    for component in fx:
        print('FX_POS', component.get_world_location())
