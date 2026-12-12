"""Build a connected, fixed-seed garden labyrinth in the expedition floor."""
import json
import random
from pathlib import Path
import unreal as u

level = u.get_editor_subsystem(u.LevelEditorSubsystem)
actors = u.get_editor_subsystem(u.EditorActorSubsystem)
worlds = u.get_editor_subsystem(u.UnrealEditorSubsystem)
floor = '/Game/Expedition/Maps/L_TianqiongExpedition'
assert not level.is_in_play_in_editor() and level.load_level(floor)
world = worlds.get_editor_world()
wall = u.load_asset('/Game/LevelPrototyping/Meshes/SM_Cube')
grid = u.load_asset('/Game/SkyCity/Blockout/MI_DevelopmentGrid')
assert wall and grid
for actor in actors.get_all_level_actors():
    label = actor.get_actor_label()
    if actor.actor_has_tag('ExpeditionMazeWall') or isinstance(actor,u.AscendJourneyTerrain):
        assert actors.destroy_actor(actor)
    elif isinstance(actor,u.StaticMeshActor):
        if actor.actor_has_tag('ExpeditionCage'):
            comp=actor.static_mesh_component
            comp.set_static_mesh(wall)
            comp.set_material(0,grid)
            ext=wall.get_bounds().box_extent
            dims=(300,300,16) if str(actor.tags[1])=='-12' else (12,225,60)
            actor.set_actor_scale3d(u.Vector(dims[0]/(2*ext.x),dims[1]/(2*ext.y),dims[2]/(2*ext.z)))
            continue
        if label.startswith(('远山','谷底草原','河湾水面','河湾村舍')):
            actor.static_mesh_component.set_collision_enabled(u.CollisionEnabled.NO_COLLISION)
            if not actor.actor_has_tag('DescentBackdropOutsideMaze'):
                loc=actor.get_actor_location()
                loc.y+=24000 if loc.y>=0 else -24000
                actor.set_actor_location(loc,False,True)
                actor.tags=list(actor.tags)+['DescentBackdropOutsideMaze']
            continue
        if label.startswith(('Expedition_SM_SkyGarden','道旁草花','谷桥','行商驿铺','旧厨房','营火','采集灌丛','旧营地灌丛','旅行行李','遗迹钱匣','木路标')):
            assert actors.destroy_actor(actor)

solids=[]

def block(label, center, size, collide=True):
    actor=actors.spawn_actor_from_class(u.StaticMeshActor,u.Vector(*center))
    actor.set_actor_label(label)
    actor.set_folder_path('Expedition/Blockout')
    actor.tags=['ExpeditionMazeWall']
    comp=actor.static_mesh_component
    comp.set_static_mesh(wall)
    comp.set_material(0,grid)
    if collide: comp.set_collision_profile_name('BlockAll')
    else: comp.set_collision_enabled(u.CollisionEnabled.NO_COLLISION)
    ext=wall.get_bounds().box_extent
    actor.set_actor_scale3d(u.Vector(size[0]/(2*ext.x),size[1]/(2*ext.y),size[2]/(2*ext.z)))
    pivot,_=actor.get_actor_bounds(False)
    actor.set_actor_location(actor.get_actor_location()+u.Vector(*center)-pivot,False,True)
    if collide and center[2]+size[2]/2>35:
        solids.append((center[0]-size[0]/2,center[1]-size[1]/2,
                       center[0]+size[0]/2,center[1]+size[1]/2))
    return actor

cols, rows = 7, 3
# The landing stays at the elevator origin. Widths and depths are in centimetres.
xs = [-1400,1400,5000,9400,12400,16400,19600,24200]
ys = [-4950,-1450,1450,5650]
door_width = 800

def center_of(i,j):
    return ((xs[i]+xs[i+1])/2,(ys[j]+ys[j+1])/2)

def doorway(a,b):
    i,j=a
    k,l=b
    x,y=center_of(i,j)
    return (xs[k] if i!=k else x, ys[l] if j!=l else y)

# Coordinates are fractions of each room's footprint, measured from its center.
# Full-height partitions shape routes. Low blocks provide sight lines and cover.
layouts = {
 (0,1): ('Landing', [(-.34,-.32,.26,.27,210),(.34,-.32,.26,.27,210),(-.31,.26,.14,.09,90),(.31,.26,.14,.09,90)]),
 (0,0): ('ForkedGallery', [(0,0,.17,.51,200),(-.34,-.34,.22,.20,220),(.34,.34,.22,.20,220)]),
 (1,0): ('ForageTerraces', [(-.28,.20,.34,.12,75),(-.32,.04,.24,.10,42),(.26,-.25,.35,.13,100)]),
 (2,0): ('CombatCourt', [(-.22,-.23,.10,.10,180),(.22,-.23,.10,.10,180),(-.22,.23,.10,.10,180),(.22,.23,.10,.10,180)]),
 (2,1): ('BrokenSpine', [(-.23,.16,.49,.10,170),(.29,-.18,.36,.12,125)]),
 (2,2): ('CampAlcove', [(-.29,.27,.31,.10,155),(-.39,.14,.10,.19,155),(.28,-.18,.20,.10,55)]),
 (3,2): ('SquadRuins', [(-.25,.12,.11,.31,170),(-.16,.24,.15,.08,75),(.22,-.17,.24,.11,135),(.30,.21,.08,.08,90)]),
 (1,2): ('SideArcade', [(x,.16,.06,.14,205) for x in (-.32,-.12,.12,.32)]),
 (0,2): ('HiddenCache', [(.16,.12,.34,.10,155),(.29,-.01,.08,.20,155),(-.26,-.27,.18,.13,65)]),
 (4,2): ('SplitHall', [(-.19,.04,.09,.47,190),(.17,-.04,.09,.47,190)]),
 (5,2): ('MarketStalls', [(x,y,.19,.12,h) for x,y,h in [(-.27,-.19,90),(-.27,.16,110),(.25,.18,75)]]),
 (6,2): ('CrossVault', [(x,y,.17,.17,240) for x in (-.32,.32) for y in (-.32,.32)]),
 (6,1): ('WatchHall', [(-.22,-.29,.42,.12,180),(.29,.18,.12,.39,180)]),
 (6,0): ('Switchback', [(-.26,.20,.45,.11,185),(.26,-.20,.45,.11,185)]),
 (5,0): ('LostCamp', [(-.29,-.24,.15,.20,115),(.23,.26,.24,.13,90),(.30,.10,.10,.13,55)]),
 (5,1): ('BrokenRing', [(0,.25,.46,.09,170),(-.20,.10,.08,.22,170),(.20,-.13,.08,.25,115),(0,-.25,.28,.09,115)]),
 (4,1): ('Storehouse', [(x,y,.16,.09,100) for x in (-.29,.02,.29) for y in (-.23,.23)]),
 (3,1): ('ServiceGate', [(-.29,0,.11,.53,210),(.27,-.29,.27,.12,155)]),
 (4,0): ('CollapsedWing', [(-.34,.30,.30,.37,225),(-.16,.36,.15,.24,165),(.29,-.22,.20,.12,95)]),
 (3,0): ('SurveyLookout', [(-.31,.29,.30,.30,210),(.31,.29,.30,.30,210),(0,-.26,.18,.10,75)]),
 (1,1): ('ReturnHall', [(-.25,-.13,.13,.37,190),(.24,.22,.29,.10,130)])
}
stations={'Exit':((0,1),0,0),'ReturnGate':((0,1),.25,.08),'Berry':((1,0),0,.10),
          'Fight':((2,0),0,0),'Camp':((2,2),-.20,.12),'Trader':((5,2),0,.03),
          'Squad':((3,2),.06,.11),'Gate':((3,1),.10,-.08),'Cache':((0,2),.17,-.06),
          'LostCamp':((5,0),-.10,-.10),'Survey':((3,0),0,.21)}

rng = random.Random(2531)
start = (0, 1)
visited, stack, openings = {start}, [start], set()
while stack:
    x, y = stack[-1]
    options = [(a,b) for a,b in ((x+1,y),(x-1,y),(x,y+1),(x,y-1))
               if 0 <= a < cols and 0 <= b < rows and (a,b) not in visited]
    if not options:
        stack.pop()
        continue
    nxt = rng.choice(options)
    openings.add(frozenset(((x,y),nxt)))
    visited.add(nxt)
    stack.append(nxt)
assert len(visited) == cols * rows
# Add a loop linking two branches near the middle of the floor.
for y in range(rows):
    edge = frozenset(((3,y),(4,y)))
    if edge not in openings:
        openings.add(edge)
        break

made = []
def place(x, y, length, vertical):
    actor=block('Blockout_Wall_%02d'%len(made),(x,y,450),
                (130,length+4,900) if vertical else (length+4,130,900))
    actor.set_actor_hidden_in_game(False)
    made.append(actor)

def seam(x,y,length,vertical,open_way):
    if not open_way:
        place(x,y,length,vertical)
        return
    section = (length-door_width)/2
    offset = (length-section)/2
    for sign in (-1,1):
        place(x if vertical else x+sign*offset,y+sign*offset if vertical else y,section,vertical)

for i,x in enumerate(xs):
    for j in range(rows):
        seam(x,(ys[j]+ys[j+1])/2,ys[j+1]-ys[j],True,frozenset(((i-1,j),(i,j))) in openings)
for i in range(cols):
    for j,y in enumerate(ys):
        seam((xs[i]+xs[i+1])/2,y,xs[i+1]-xs[i],False,frozenset(((i,j-1),(i,j))) in openings)

# Keep the gameplay anchors and their editor-authored signs together on rebuild.
all_actors=actors.get_all_level_actors()
for marker in [a for a in all_actors if isinstance(a,u.TargetPoint) and a.tags and str(a.tags[0]) in stations]:
    (i,j),u_pos,v_pos=stations[str(marker.tags[0])]
    cx,cy=center_of(i,j)
    old=marker.get_actor_location()
    new=u.Vector(cx+u_pos*(xs[i+1]-xs[i]),cy+v_pos*(ys[j+1]-ys[j]),old.z)
    for sign in all_actors:
        if isinstance(sign,u.TextRenderActor):
            pos=sign.get_actor_location()
            if abs(pos.x-old.x)<1 and abs(pos.y-old.y)<1:
                sign.set_actor_location(pos+new-old,False,True)
    marker.set_actor_location(new,False,True)
for nav in [a for a in all_actors if isinstance(a,u.NavMeshBoundsVolume)]:
    nav.set_actor_location(u.Vector((xs[-1]+xs[0])/2,(ys[-1]+ys[0])/2,100),False,True)
    _,ext=nav.get_actor_bounds(False)
    if ext.x>0 and ext.y>0:
        scale=nav.get_actor_scale3d()
        nav.set_actor_scale3d(u.Vector(scale.x*(xs[-1]-xs[0]+400)/(2*ext.x),scale.y*(ys[-1]-ys[0]+400)/(2*ext.y),scale.z))
night = u.load_asset('/Game/LevelPrototyping/Blueprints/DA_Lighting_Night')
rig = next(a for a in actors.get_all_level_actors() if isinstance(a,u.AscendLevelVisuals))
assert rig.set_time_index(list(rig.da_list).index(night))
for key, tint in [('Camp',(1,.45,.16)),('Exit',(.30,.72,1)),('Survey',(.38,.72,.76))]:
    marker = next(a for a in actors.get_all_level_actors() if isinstance(a,u.TargetPoint) and a.actor_has_tag(key))
    lamp = actors.spawn_actor_from_class(u.PointLight,marker.get_actor_location()+u.Vector(0,0,140))
    lamp.tags = ['ExpeditionMazeWall']
    lamp.set_actor_label('GardenMaze_Beacon_'+key)
    lamp.set_folder_path('Expedition/Maze')
    c = lamp.get_component_by_class(u.PointLightComponent)
    c.set_mobility(u.ComponentMobility.MOVABLE)
    c.set_light_color(u.LinearColor(*tint,1))
    c.set_intensity(12)
    c.set_attenuation_radius(525)
    c.set_cast_shadows(False)
lib = u.EditorAssetLibrary
ed = u.MaterialEditingLibrary
for i in range(cols):
    for j in range(rows):
        width,depth=xs[i+1]-xs[i],ys[j+1]-ys[j]
        cx,cy=center_of(i,j)
        center=u.Vector(cx,cy,100)
        theme,features=layouts[i,j]
        for n,(ox,oy,w,h,height) in enumerate(features):
            prop=block('%s_%02d'%(theme,n),(cx+width*ox,cy+depth*oy,height/2),(width*w,depth*h,height))
            prop.set_folder_path('Expedition/Blockout/Rooms/'+theme)
        block('Blockout_Room_%d_%d_Floor'%(i,j),(center.x,center.y,-25),(width,depth,50))
        room=actors.spawn_actor_from_class(u.TriggerBox,center)
        room.tags=['ExpeditionMazeWall','ExpeditionRoom']
        room.set_actor_label('Expedition_Room_%d_%d'%(i,j))
        room.get_component_by_class(u.BoxComponent).set_box_extent(u.Vector(width/2,depth/2,300))
        room.get_component_by_class(u.BoxComponent).set_collision_enabled(u.CollisionEnabled.NO_COLLISION)
flame_path='/Game/Expedition/Art/M_BlockoutTorchFlame'
flame=u.load_asset(flame_path) if lib.does_asset_exist(flame_path) else u.AssetToolsHelpers.get_asset_tools().create_asset('M_BlockoutTorchFlame','/Game/Expedition/Art',u.Material,u.MaterialFactoryNew())
flame.set_editor_property('blend_mode',u.BlendMode.BLEND_ADDITIVE)
flame.set_editor_property('shading_model',u.MaterialShadingModel.MSM_UNLIT)
flame.set_editor_property('two_sided',True)
ed.delete_all_material_expressions(flame)
uv=ed.create_material_expression(flame,u.MaterialExpressionTextureCoordinate)
clock=ed.create_material_expression(flame,u.MaterialExpressionTime)
frame=ed.create_material_expression(flame,u.MaterialExpressionCustom)
frame.set_editor_property('output_type',u.CustomMaterialOutputType.CMOT_FLOAT2)
inputs=[]
for name in ['UV','T']:
    port=u.CustomInput()
    port.set_editor_property('input_name',name)
    inputs.append(port)
frame.set_editor_property('inputs',inputs)
frame.set_editor_property('code','float n=24+floor(fmod(T*16,24)); return (float2(fmod(n,8),floor(n/8))+clamp(UV,0.01,0.99))/8;')
assert ed.connect_material_expressions(uv,'',frame,'UV') and ed.connect_material_expressions(clock,'',frame,'T')
sample=ed.create_material_expression(flame,u.MaterialExpressionTextureSample)
sample.texture=u.load_asset('/Game/ArtAsset/Textures/FX/Fire/storm_fb_fire_01_hq')
assert sample.texture and ed.connect_material_expressions(frame,'',sample,'UVs')
gain=ed.create_material_expression(flame,u.MaterialExpressionMultiply)
gain.set_editor_property('const_b',3)
assert ed.connect_material_expressions(sample,'RGB',gain,'A') and ed.connect_material_property(gain,'',u.MaterialProperty.MP_EMISSIVE_COLOR)
ed.recompile_material(flame)
assert lib.save_loaded_asset(flame,False)
for edge in openings:
    (ax,ay),(bx,by)=sorted(edge)
    x,y=doorway((ax,ay),(bx,by))
    for side in (-1,1):
        block('Blockout_DoorJamb',(x+side*390*(by-ay),y+side*390*(bx-ax),76),(45,45,152))
    # Offset the inner screen so the wide door turns into two traversable side aisles.
    normal_x,normal_y=bx-ax,by-ay
    tangent_x,tangent_y=by-ay,bx-ax
    sx=x+normal_x*560+tangent_x*85
    sy=y+normal_y*560+tangent_y*85
    block('Blockout_DoorScreen',(sx,sy,450),(90,930,900) if normal_x else (930,90,900))
    threshold=block('Blockout_Threshold',(x,y,1),(72,760,2) if bx!=ax else (760,72,2),False)
    threshold.tags=list(threshold.tags)+['ExpeditionPassage']
    for side in (-1,1):
        # One torch inside each room, on opposite sides of the threshold.
        tx=x+side*(100*(bx-ax)+370*(by-ay))
        ty=y+side*(100*(by-ay)+370*(bx-ax))
        torch=actors.spawn_actor_from_class(u.StaticMeshActor,u.Vector(tx,ty,0))
        torch.set_actor_label('Blockout_Torch')
        torch.set_folder_path('Expedition/Blockout/Torches')
        torch.tags=['ExpeditionMazeWall']
        tc=torch.static_mesh_component
        tc.set_static_mesh(u.load_asset('/Game/ArtAsset/EchoesDemo/Meshes/SM_Civ_Torch_08fc12c723bd'))
        tc.set_collision_enabled(u.CollisionEnabled.NO_COLLISION)
        torch.set_actor_rotation(u.Rotator(roll=-90),False)
        factor=125/(2*tc.static_mesh.get_bounds().box_extent.y)
        torch.set_actor_scale3d(u.Vector(factor,factor,factor))
        center,ext=torch.get_actor_bounds(False)
        torch.set_actor_location(torch.get_actor_location()+u.Vector(tx,ty,ext.z)-center,False,True)
        top=u.Vector(tx,ty,125)
        for yaw in (0,90):
            fire=actors.spawn_actor_from_class(u.StaticMeshActor,top+u.Vector(0,0,22),u.Rotator(pitch=55,yaw=yaw,roll=0))
            fire.tags=['ExpeditionMazeWall']
            fire.set_actor_label('Blockout_TorchFlame')
            fire.set_folder_path('Expedition/Blockout/Torches')
            fc=fire.static_mesh_component
            fc.set_static_mesh(u.load_asset('/Engine/BasicShapes/Plane'))
            fc.set_material(0,flame)
            fc.set_cast_shadow(False)
            fc.set_collision_enabled(u.CollisionEnabled.NO_COLLISION)
            fire.set_actor_scale3d(u.Vector(.88,.54,1))
        lamp=actors.spawn_actor_from_class(u.PointLight,top+u.Vector(0,0,16))
        lamp.tags=['ExpeditionMazeWall']
        lamp.set_actor_label('Blockout_TorchLight')
        lamp.set_folder_path('Expedition/Blockout/Torches')
        c=lamp.get_component_by_class(u.PointLightComponent)
        c.set_mobility(u.ComponentMobility.MOVABLE)
        c.set_light_color(u.LinearColor(1,.39,.10,1))
        c.set_intensity(24)
        c.set_attenuation_radius(380)
        c.set_cast_shadows(False)
        c.set_editor_property('max_draw_distance',2600)
for marker in actors.get_all_level_actors():
    if isinstance(marker,u.TargetPoint) and marker.tags:
        key=str(marker.tags[0])
        if key!='Exit':
            loc=marker.get_actor_location()
            block('Blockout_Station_'+key,(loc.x,loc.y,6),(110,110,12),False)
# Check a conservative 42 cm capsule clearance from all doorways to each station.
from collections import deque
for i,j in visited:
    required=[]
    for edge in openings:
        if (i,j) not in edge: continue
        other=next(cell for cell in edge if cell!=(i,j))
        x,y=doorway(*sorted(edge))
        required.append((x+(i-other[0])*140,y+(j-other[1])*140))
    cx,cy=center_of(i,j)
    width,depth=xs[i+1]-xs[i],ys[j+1]-ys[j]
    for cell,ox,oy in stations.values():
        if cell==(i,j): required.append((cx+ox*width,cy+oy*depth))
    local=[r for r in solids if r[0]<xs[i+1]+45 and r[2]>xs[i]-45 and r[1]<ys[j+1]+45 and r[3]>ys[j]-45]
    nodes={(x,y) for x in range(60,width,80) for y in range(60,depth,80)
           if not any(a-43<=xs[i]+x<=c+43 and b-43<=ys[j]+y<=d+43 for a,b,c,d in local)}
    def nearest(point):
        x,y=point[0]-xs[i],point[1]-ys[j]
        node=min(nodes,key=lambda n:(x-n[0])**2+(y-n[1])**2)
        assert (x-node[0])**2+(y-node[1])**2 < 130**2,(i,j,point)
        return node
    queue=deque([nearest(required[0])]); reached=set(queue)
    while queue:
        x,y=queue.popleft()
        for n in ((x+80,y),(x-80,y),(x,y+80),(x,y-80)):
            if n in nodes and n not in reached:
                reached.add(n);queue.append(n)
    assert all(nearest(point) in reached for point in required),(i,j)
# Validate all intended doorways with an Archer-sized sweep across the threshold.
for edge in openings:
    (ax,ay),(bx,by) = sorted(edge)
    x,y = doorway((ax,ay),(bx,by))
    g = u.Vector(x,y,0)
    middle = g+u.Vector(0,0,110)
    delta = u.Vector((bx-ax)*120,(by-ay)*120,0)
    across = u.Vector(by-ay,bx-ax,0)
    for shift in (0,-110,110):
        line = middle+across*shift
        hit = u.SystemLibrary.capsule_trace_single(world,line-delta,line+delta,42,88,
            u.TraceTypeQuery.TRACE_TYPE_QUERY1,False,[],u.DrawDebugTrace.NONE,True)
        if not hit:
            break
    assert not hit, (x,y,hit.to_tuple()[9].get_actor_label())
assert level.save_current_level()
report = dict(rooms=len(visited),passages=len(openings),walls=len(made),seed=2531)
Path(u.Paths.project_saved_dir(),'ExpeditionMaze.json').write_text(json.dumps(report))
assert level.load_level('/Game/Expedition/Maps/L_SkyHarbor')

