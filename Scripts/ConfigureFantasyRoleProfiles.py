"""Clone role data with retargeted references; original Manny profiles remain available."""
import unreal,json
from pathlib import Path
root=Path(unreal.Paths.project_dir());lib=unreal.EditorAssetLibrary
roles=json.loads((globals().get('report_dir', root/'Saved')/'FantasyRoleAnimationMap.json').read_text())
reports=[]
def fields(obj):
    for name in dir(obj):
        if name.startswith('_'):continue
        try:value=obj.get_editor_property(name)
        except Exception:continue
        yield name,value

for role in roles:
    remap={p:unreal.load_asset(v) for p,v in role['animation_remap'].items()}
    copies={}
    for path in role['data_assets']:
        original=unreal.load_asset(path)
        name=original.get_name().replace('_Manny','')+'_'+role['name']
        dest=role['folder']+'/Configuration/'+name
        copy=unreal.load_asset(dest) or lib.duplicate_asset(path,dest)
        assert copy
        copies[path]=copy
    def convert(value):
        if isinstance(value,unreal.Object):
            path=value.get_path_name().split('.')[0]
            if isinstance(value,unreal.AnimBlueprintGeneratedClass) and path in remap:return remap[path].generated_class()
            return remap.get(path,copies.get(path,value))
        if isinstance(value,unreal.Array):return [convert(v) for v in value]
        if isinstance(value,unreal.StructBase):
            for n,v in list(fields(value)):
                if isinstance(v,(unreal.Object,unreal.Array,unreal.StructBase)):
                    converted=convert(v)
                    if converted!=v:value.set_editor_property(n,converted)
            return value
        return value
    for path,copy in copies.items():
        original=unreal.load_asset(path)
        for name,value in list(fields(original)):
            if isinstance(value,(unreal.Object,unreal.Array,unreal.StructBase)):
                copy.set_editor_property(name,convert(value))
        assert lib.save_loaded_asset(copy,False)
    new_profile=copies[role['source_profile'].split('.')[0]]
    if role['role']=='Archer':
        source=unreal.load_asset(role['source_profile'])
        for field in ('bow_draw_montage','bow_release_montage'):
            new_profile.set_editor_property(field,convert(source.get_editor_property(field)))
        assert lib.save_loaded_asset(new_profile,False)
    target_abp=remap[role['source_abp']]
    target_skeleton=unreal.load_asset(role['mesh']).get_editor_property('skeleton')
    relaxed_blend=next(o for p,o in remap.items() if isinstance(o,unreal.BlendSpace) and 'Relaxed' in o.get_name())
    relaxed_idle=next(o for p,o in remap.items() if isinstance(o,unreal.AnimSequence) and p.endswith('/'+{'Saber':'Saber_Idle_Seq','Fighter':'Fighter_Idle_Seq','Archer':'Archer_AS_Idle_Seq'}[role['role']]))
    assert unreal.AscendMeleeEditorLibrary.configure_combat_state_variants(target_abp,relaxed_blend,relaxed_idle,new_profile)
    for obj in remap.values():
        if isinstance(obj,unreal.AnimMontage):
            slot=unreal.AscendMeleeEditorLibrary.get_montage_slot(obj)
            assert unreal.AscendMeleeEditorLibrary.set_montage_slot(obj,slot)
            assert lib.save_loaded_asset(obj,False)
    assert lib.save_loaded_asset(target_skeleton,False)
    unreal.BlueprintEditorLibrary.compile_blueprint(target_abp)
    assert lib.save_loaded_asset(target_abp,False)
    role['profile']=new_profile.get_path_name();role['abp']=target_abp.get_path_name()
    role['data_remap']={p:o.get_path_name() for p,o in copies.items()}
    reports.append(role)
(globals().get('report_dir', root/'Saved')/'FantasyRoleConfiguration.json').write_text(json.dumps(reports,indent=2))
print('FANTASY_PROFILES_READY')
