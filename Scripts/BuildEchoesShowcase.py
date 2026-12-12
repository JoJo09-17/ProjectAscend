import sys,json,gc
from pathlib import Path
import unreal
sys.path.insert(0,str(Path(unreal.Paths.project_dir()).resolve()/'Scripts'))
from EchoesMapCommon import *
unreal.load_module('BinkAudioDecoder')
manifest=json.loads((SOURCE/'Showcase/showcase_manifest.json').read_text())
overrides=json.loads((SOURCE/'Showcase/showcase_material_overrides.json').read_text())['overrides']
world,path=begin_map('L_Echoes_AssetShowcase')
floor=solid_material('M_Gallery_Floor',(.025,.04,.065))
plinth=solid_material('M_Gallery_Plinth',(.07,.10,.14))
frame=solid_material('M_Gallery_Frame',(.018,.024,.033))
cube('Gallery_Floor',(4700,1450,-50),(11200,5700,100),floor,collision=True)
cube('Main_Aisle',(4700,1600,1),(11000,500,2),solid_material('M_Gallery_Aisle',(.09,.15,.20)))
zone_colors={}
for zone in manifest['zones']:
    accent=solid_material('M_Zone_'+zone['id'],zone['accent_rgb'],True);zone_colors[zone['id']]=accent
    x,y,z=zone['origin_cm']
    cube(zone['id']+'_Zone',(x+825,y+275,-4),(2200,1300,8),plinth)
    cube(zone['id']+'_Accent',(x+825,y-385,14),(2160,10,28),accent)
    # Front-facing signage, offset above exhibits without intersecting them.
    text(zone['id']+'_Title',zone['title'],(x+825,y-390,665),70)
    text(zone['id']+'_Subtitle',zone['subtitle'],(x+825,y-390,595),22)

report={'exhibits':[],'audio_stations':[],'errors':[],'limitations':manifest['limitations']}
for row in manifest['exhibits']:
    label=row['exhibit_id'];x,y,z=row['display_center_cm'];folder='Gallery/'+row['category']
    accent=zone_colors[row['category']]
    cube(label+'_Pedestal',(x,y,10),row['pedestal_size_cm'],plinth,folder)
    cube(label+'_Edge',(x,y-212,22),(425,5,5),accent,folder)
    obj=unreal.load_asset(row['asset']);assert obj,row['asset']
    if row['type']=='Mesh':
        rot=matrix_rotation(row['candidate_rotation_matrix'])
        a=mesh_actor(obj,label,row['candidate_actor_location_cm'],(row['uniform_display_scale'],)*3,rot,folder=folder)
        if label in overrides:
            for i,slot in enumerate(obj.get_editor_property('static_materials')):
                match=re.search(r'Slot_(\d+)',str(slot.get_editor_property('imported_material_slot_name')))
                si=int(match.group(1)) if match else i
                a.static_mesh_component.set_material(i,lib.load_asset(overrides[label]['material_assets'][si]))
    elif row['type']=='Material':
        diameter=row['display_sphere_diameter_cm']
        a=mesh_actor('/Engine/BasicShapes/Sphere',label,(x,y,z+diameter*.5),(diameter/100,)*3,material=obj,folder=folder)
    elif row['type'] in ('Texture2D','Sprite'):
        w,h=row['dimensions'];factor=min(360/w,300/h);w*=factor;h*=factor
        cube(label+'_Frame',(x,y+3,z+190),(w+20,16,h+20),frame,folder)
        mat=image_material('M_Panel_'+label,obj)
        # BasicShapes Plane UVs need both panel axes reversed for an upright image.
        a=mesh_actor('/Engine/BasicShapes/Plane',label,(x,y-6,z+190),(w/100,h/100,1),
                     matrix_rotation([[-1,0,0],[0,0,-1],[0,-1,0]]),mat,folder)
    elif row['type']=='Audio':
        cube(label+'_Speaker',(x,y,z+115),(150,80,230),frame,folder)
        for h in (z+65,z+165):
            mesh_actor('/Engine/BasicShapes/Sphere',label+'_Cone_'+str(h),(x,y-40,h),(0.9,.12,.9),material=accent,folder=folder)
        duplicate_path=DEST+'/Support/Audio/A_Loop_'+label
        sample=lib.load_asset(duplicate_path) if lib.does_asset_exist(duplicate_path) else lib.duplicate_asset(row['asset'],duplicate_path)
        assert sample
        sample.set_editor_property('looping',True)
        lib.set_metadata_tag(sample,'EchoesMapOwner',OWNER)
        assert lib.save_loaded_asset(sample,False)
        a=spawn(unreal.AmbientSound,label+'_Listen',(x,y-110,130),folder=folder)
        comp=a.audio_component;comp.set_sound(sample)
        settings=unreal.SoundAttenuationSettings()
        for k,v in dict(attenuate=True,spatialize=True,attenuation_shape=unreal.AttenuationShape.SPHERE,
                        attenuation_shape_extents=unreal.Vector(60,0,0),falloff_distance=160).items():settings.set_editor_property(k,v)
        comp.set_editor_property('override_attenuation',True);comp.adjust_attenuation(settings)
        comp.set_editor_property('auto_activate',True);comp.set_volume_multiplier(.3)
        text(label+'_ListenLabel','MOVE CLOSE TO LISTEN',(x,y-230,135),21,(110,230,220),folder=folder)
        report['audio_stations'].append({'actor':a.get_name(),'sample':sample.get_path_name(),'outer_radius_cm':220,'looping':True})
    text(label+'_Label',row['label'],row['label_location_cm'],27,folder=folder)
    report['exhibits'].append({'id':label,'asset':row['asset'],'actor':a.get_name(),'type':row['type']})

text('Gallery_Title','ECHOES / RECOVERED ASSET GALLERY',(4700,-1120,760),130)
text('Gallery_Help','54 EXHIBITS  |  W A S D: FLY  /  Q E: DOWN UP  |  AUDIO: MOVE CLOSE',(4700,-1120,595),37)
text('Gallery_Limits','STATIC RECOVERY / PREVIEW MATERIALS / NO RIG OR ANIMATION',(4700,-1120,500),27,(155,185,205))
camera=setup_view(world,(4700,1000,150),(4700,-7500,6500),(4700,-900,170))
# Additional useful cameras for inspecting the dense gallery rather than only a distant overview.
for zone in manifest['zones']:
    x,y,z=zone['origin_cm'];eye=(x+825,y-1450,900);target=(x+825,y+250,160)
    spawn(unreal.CameraActor,'Camera_'+zone['id'],eye,unreal.MathLibrary.find_look_at_rotation(unreal.Vector(*eye),unreal.Vector(*target)),'Setup/Cameras')
save_map(world,path,report)
