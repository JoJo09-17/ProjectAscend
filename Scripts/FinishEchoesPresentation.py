import unreal,json,sys
from pathlib import Path
root=Path(unreal.Paths.project_dir()).resolve();sys.path.insert(0,str(root/'Scripts'))
from EchoesMapCommon import *
for name in ('L_Echoes_Forest_Prologue_02','L_Echoes_AssetShowcase'):
    path=DEST+'/'+name;assert levels.load_level(path)
    world=editor.get_editor_world();items=actors.get_all_level_actors()
    for a in items:
        label=a.get_actor_label()
        if label=='Preview_Sky':a.light_component.recapture_sky()
        if 'Showcase' in name:
            if isinstance(a,unreal.TextRenderActor) and (label.endswith('_Title') or label.endswith('_Subtitle')) and not label.startswith('Gallery_'):
                p=a.get_actor_location();p.z=665 if label.endswith('_Title') else 595;a.set_actor_location(p,False,False)
            if isinstance(a,unreal.StaticMeshActor) and label.startswith('textures_ui_') and len(label)==14:
                a.set_actor_rotation(matrix_rotation([[-1,0,0],[0,0,-1],[0,-1,0]]),False)
    report=json.loads((SAVE/(name+'.json')).read_text())
    report['presentation']={'lighting':'Shared ProjectAscend LevelVisuals / DevelopmentMap lighting preset','foliage':'Source serialized albedo-tint palette approximation; original custom shader is unresolved','vertex_colors':'105 source sidecars preserved; not written to UE meshes because GeometryScripting binary is incompatible'}
    save_map(world,path,report)
unreal.SystemLibrary.execute_console_command(editor.get_editor_world(),'r.ScreenPercentage 100')
