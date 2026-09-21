"""Run in Unreal Editor. Validate migrated assets and briefly simulate the gallery.

Does not save assets, modify production maps, or change simulation parameters.
"""
import json
import time
from pathlib import Path
import unreal

ROOT = Path(unreal.Paths.project_dir()).resolve()
OUT = ROOT / 'Saved/FluidNinjaMigration/validation.json'
GALLERY = '/Game/FluidNinjaLive/Cpp/Comparison/NinjaLive_BP_vs_CPP_AllCases'
CASES = ['NinjaLive1','NinjaLive2','NinjaLive3_2','NinjaLive4','NinjaLive5','NinjaLive6','NinjaLive7','NinjaLive8','NinjaLive9','NinjaLiveArea1','NinjaLive10']
result = {'status':'running','project':str(ROOT),'blueprints':[], 'errors':[]}

def save():
    OUT.parent.mkdir(parents=True, exist_ok=True)
    OUT.write_text(json.dumps(result, ensure_ascii=False, indent=2), encoding='utf-8')

def fail(message):
    result['errors'].append(str(message))
    result['status']='failed'
    save()
    unreal.log_error('FLUIDNINJA_MIGRATION: '+str(message))

try:
    registry=unreal.AssetRegistryHelpers.get_asset_registry()
    registry.search_all_assets(True)
    assets=registry.get_assets_by_path('/Game/FluidNinjaLive', recursive=True)
    result['registered_assets']=len(assets)
    missing=set()
    options=unreal.AssetRegistryDependencyOptions(include_soft_package_references=True, include_hard_package_references=True,
        include_searchable_names=False, include_soft_management_references=False, include_hard_management_references=False)
    for asset in assets:
        for dep in registry.get_dependencies(asset.package_name, options):
            name=str(dep)
            if name.startswith('/Script/') or name.startswith('/Memory/'):
                continue
            if not registry.get_assets_by_package_name(dep):
                missing.add(name)
    result['missing_dependency_packages']=sorted(missing)
    known_legacy={
        '/Game/FluidNinjaLive/UseCases/005_VehicleTrail/Sedan/Sedan_AnimBP',
        '/Game/FluidNinjaLive/UseCases/005_VehicleTrail/Sedan/Sedan_BackWheel',
        '/Game/FluidNinjaLive/UseCases/005_VehicleTrail/Sedan/Sedan_FrontWheel'}
    result['known_source_legacy_missing']=sorted(missing & known_legacy)
    if missing-known_legacy: raise RuntimeError('Unexpected missing packages: '+', '.join(sorted(missing-known_legacy)))
    # A baseline warning must not hide a missing dependency in the actual gallery.
    visited=set()
    pending=[GALLERY]
    while pending:
        package=pending.pop()
        if package in visited: continue
        visited.add(package)
        for dep in registry.get_dependencies(package, options):
            name=str(dep)
            if name in missing: raise RuntimeError('Gallery depends on missing package '+name)
            if name.startswith('/Game/FluidNinjaLive/'): pending.append(name)
    result['gallery_dependency_packages']=len(visited)
    for case in CASES:
        path='/Game/FluidNinjaLive/Cpp/Level01/BP_Level01_'+case+'_Cpp'
        bp=unreal.load_asset(path)
        assert bp, 'Cannot load '+path
        generated=unreal.load_class(None, path+'.'+path.rsplit('/',1)[-1]+'_C')
        assert generated, 'Cannot load generated class '+path
        result['blueprints'].append(path)
    level=unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
    assert level.load_level(GALLERY), 'Gallery failed to load'
    actors=unreal.get_editor_subsystem(unreal.EditorActorSubsystem).get_all_level_actors()
    rigs=[a for a in actors if isinstance(a,unreal.FluidNinjaComparisonRig)]
    assert len(rigs)==11, 'Expected 11 pairs, got '+str(len(rigs))
    result['gallery_pairs']=len(rigs)
    for rig in rigs:
        assert rig.get_editor_property('ReferenceSim') and rig.get_editor_property('NativeSim'), 'Unbound gallery pair'
    save()
    level.editor_request_begin_play()
    started=time.monotonic()
    samples=[]
    callback=None

    def tick(delta):
        global callback
        try:
            elapsed=time.monotonic()-started
            if elapsed < 20: return
            world=unreal.EditorLevelLibrary.get_game_world()
            if not world:
                if elapsed < 120: return
                raise RuntimeError('PIE world unavailable')
            live=unreal.GameplayStatics.get_all_actors_of_class(world,unreal.FluidNinjaCppActor)
            states=[]
            for actor in live:
                component=actor.get_editor_property('NinjaLiveComponent')
                preset=component.get_editor_property('DefaultPresetAsset')
                loaded=component.get_editor_property('LoadedPresetAsset')
                states.append({'actor':actor.get_name(),'class':actor.get_class().get_name(),
                    'initialized':bool(component.get_editor_property('InitDone')),
                    'render_targets':len(component.get_editor_property('RenderTargetsMap')),
                    'painter_bound':bool(component.get_editor_property('NiagaraBasedPainter')),
                    'data_asset':loaded.get_path_name() if loaded else None,
                    'uses_data_asset':bool(preset and loaded==preset and component.get_editor_property('LoadedDataTable') is None)})
            if len(states)!=11 or not all(s['initialized'] and s['render_targets']>0 and s['uses_data_asset'] for s in states):
                if elapsed < 120: return
                raise RuntimeError('Native runtime state invalid: '+str(states))
            samples.append(states)
            if len(samples)<2: return
            result['runtime_samples']=samples
            result['status']='passed'
            result['scope']='11 native actors initialized with render targets in PIE; static dependency scan and 11 paired bindings. Not full effect parity or Shipping validation.'
            save()
            unreal.unregister_slate_post_tick_callback(callback)
            level.editor_request_end_play()
            unreal.log('FLUIDNINJA_MIGRATION_PASSED')
        except Exception as error:
            fail(error)
            if callback is not None: unreal.unregister_slate_post_tick_callback(callback)
            level.editor_request_end_play()
    callback=unreal.register_slate_post_tick_callback(tick)
except Exception as error:
    fail(error)
    raise
