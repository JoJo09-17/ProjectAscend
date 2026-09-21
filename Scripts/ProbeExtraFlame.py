"""Survey what can produce an extra flame: active Niagara systems and the fluid's output bindings."""
import unreal

editor = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
level_editor = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)

worlds = [('editor', editor.get_editor_world())]
try:
    if level_editor.is_in_play_in_editor():
        worlds.append(('pie', editor.get_game_world()))
except Exception:  # noqa: BLE001
    pass

for label, world in worlds:
    if world is None:
        continue
    print(f'===== world: {label} =====')

    niagara = []
    fluids = []
    for actor in unreal.GameplayStatics.get_all_actors_of_class(world, unreal.Actor):
        try:
            components = actor.get_components_by_class(unreal.NiagaraComponent)
        except Exception:  # noqa: BLE001
            components = []
        for comp in components or []:
            system = comp.get_editor_property('Asset')
            niagara.append((actor.get_name(), comp.get_name(),
                            system.get_path_name() if system else None,
                            comp.is_active()))
        fluid = None
        try:
            fluid = actor.get_component_by_class(unreal.FluidNinjaCppComponent)
        except Exception:  # noqa: BLE001
            fluid = None
        if fluid is not None:
            fluids.append((actor, fluid))

    print(f'  niagara components: {len(niagara)}')
    for actor_name, comp_name, system, active in niagara:
        print(f'    {actor_name}.{comp_name}  {"ACTIVE" if active else "inactive"}  {system}')

    print(f'  fluid components: {len(fluids)}')
    for actor, fluid in fluids:
        def get(name):
            try:
                return fluid.get_editor_property(name)
            except Exception:  # noqa: BLE001
                return '<n/a>'
        rt = get('InputRenderTarget')
        print(f'    {actor.get_name()}: use_rt_input={get("UseRenderTargetAsInput")} '
              f'input_rt={rt.get_name() if rt and not isinstance(rt, str) else rt}')
        print(f'      out_mat_selected={get("OutputMaterialSelected")} '
              f'out_mats={len(get("OutputMaterials")) if not isinstance(get("OutputMaterials"), str) else get("OutputMaterials")}')
        for field in ('Apply1stOutMatToActorsWithTag', 'Apply2ndOutMatToActorsWithTag',
                      'Apply3rdOutMatToActorsWithTag', 'Apply1stOutMatToComponentsWithTag',
                      'Apply2ndOutMatToComponentsWithTag', 'Apply3rdOutMatToComponentsWithTag',
                      'FeedTaggedActorNiagaraComponent'):
            value = get(field)
            text = value.to_string() if hasattr(value, 'to_string') else str(value)
            print(f'      {field} = {text}')
        print(f'      Make1stOutputAvailableForNiagara={get("Make1stOutputAvailableForNiagara")} '
              f'TraceMeshInvisible={get("TraceMeshInvisible")} '
              f'ShowTraceMeshOnStandaloneOwner={get("ShowTraceMeshOnStandaloneOwner")}')
        secondary = get('SecondaryOutputMaterials')
        tertiary = get('TertiaryOutputMaterials')
        print(f'      SecondaryOutputMaterials={len(secondary) if not isinstance(secondary, str) else secondary} '
              f'TertiaryOutputMaterials={len(tertiary) if not isinstance(tertiary, str) else tertiary}')
