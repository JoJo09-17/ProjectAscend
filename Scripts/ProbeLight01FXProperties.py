import unreal
s=unreal.load_asset('/Game/Combat/FX/NS_AttackMelee_001')
task=unreal.AssetExportTask()
task.object=s
task.filename=unreal.Paths.project_saved_dir()+'Light01ModelFX/system.t3d'
task.automated=True
task.prompt=False
task.replace_identical=True
task.exporter=unreal.ObjectExporterT3D()
print('EXPORT',unreal.Exporter.run_asset_export_task(task))
for prop in ('emitter_handles','SystemSpawnScript','SystemUpdateScript'):
    try:
        v=s.get_editor_property(prop)
        print('SYSTEM_PROP',prop,v)
        if prop=='emitter_handles':
            for h in v:
                for hp in ('id','name','instance','versioned_instance'):
                    try:
                        e=h.get_editor_property(hp)
                        print('HANDLE',hp,e)
                        if hp=='versioned_instance':
                            print('VERSION',e.get_editor_property('emitter'))
                    except Exception as err: print('ERROR',str(err))
    except Exception as err: print('ERROR',str(err))
print('WEAPON',unreal.load_asset('/Game/ArtAsset/Animations/Katana_Animations/Demo/Mannequin_UE4/Character/Mesh/Katana_sword').get_bounds())
print('ENUM_EXPORTERS',[n for n in dir(unreal) if 'Exporter' in n and ('Text' in n or 'T3D' in n)])
