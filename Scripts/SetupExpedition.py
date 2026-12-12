"""Author the two standalone expedition maps and their shared cloud material."""
import math
import random
from pathlib import Path
import unreal as u

BASE='/Game/Expedition'
CITY=BASE+'/Maps/L_SkyHarbor'
FLOOR=BASE+'/Maps/L_TianqiongExpedition'
lib=u.EditorAssetLibrary
levels=u.get_editor_subsystem(u.LevelEditorSubsystem)
actors=u.get_editor_subsystem(u.EditorActorSubsystem)
tools=u.AssetToolsHelpers.get_asset_tools()
def load(path):
    obj=u.load_asset(path)
    assert obj,path
    return obj

def mesh(label,path,pos,scale=(1,1,1),yaw=0,material=None,collision=False,movable=False):
    a=spawn(u.StaticMeshActor,label,pos,yaw)
    c=a.static_mesh_component
    if movable:c.set_mobility(u.ComponentMobility.MOVABLE)
    c.set_static_mesh(load(path))
    if material:
        for i in range(max(1,c.get_num_materials())):c.set_material(i,material)
    if not collision:c.set_collision_enabled(u.CollisionEnabled.NO_COLLISION)
    else:c.set_collision_profile_name('BlockAll')
    a.set_actor_scale3d(u.Vector(*scale))
    return a

def spawn(cls,label,pos,yaw=0):
    a=actors.spawn_actor_from_class(cls,u.Vector(*pos),u.Rotator(yaw=yaw))
    assert a,label
    a.set_actor_label(label);a.set_folder_path('First Expedition')
    return a

def point(key,title,x,y):
    a=spawn(u.TargetPoint,key,(x,y,20));a.set_editor_property('tags',[key])
    text=spawn(u.TextRenderActor,title,(x,y,155),180)
    c=text.get_component_by_class(u.TextRenderComponent)
    c.set_text(u.Text(title));c.set_world_size(46)
    c.set_horizontal_alignment(u.HorizTextAligment.EHTA_CENTER)

def cloud_material():
    import runpy
    return runpy.run_path(str(Path(__file__).with_name('ExpeditionCloudMaterials.py')))['near_cloud']()

cube='/Engine/BasicShapes/Cube'
tile='/Game/ArtAsset/Scene/Architecture/SM_SkyCity_FloorTile'
tree='/Game/ArtAsset/Scene/Foliage/SM_SkyCity_Tree'
island='/Game/ArtAsset/Scene/Rock/SM_SkyCity_Island'
dais='/Game/ArtAsset/Scene/Architecture/SM_SkyCity_TravelDais'
rng=random.Random(7652)
medieval='/Game/MedievalHouse/Meshes/'
platform='/Game/ArtAsset/Scene/Architecture/SM_SkyCity_RoomPlatform'
cottage='/Game/Journey/Tianqiong/SM_JourneyCottage'
def house(name,x,y,size=1):
    f=.47*size
    return mesh(name,cottage,(x,y,2),(f,f,f),yaw=90)

def paving(name,x,y,tiles):
    for i in range(tiles):
        mesh(name,tile,(x+i*294,y,3),(.49,.49,.18))

def dress_city():
    house('冒险家协会',140,-700,1.35)
    house('冒险家银行',1350,-675,.98)
    house('补给商铺',890,830,.95)
    for i,(asset,x,y,f) in enumerate([('SM_Bavel',730,365,.85),('SM_SingleCret',970,388,.9),('SM_SingleCret',1040,360,.7),('SM_Benches_001',-180,-365,.8),('SM_RoadSign',1880,210,.85)]):
        mesh(asset,medieval+asset,(x,y,5),(f,f,f))
    mesh('升降台',dais,(2060,0,5),(.93,.93,.8))
    mesh('井口门架','/Game/ArtAsset/Scene/Architecture/SM_SkyCity_Gate',(2180,0,7),(.43,.43,.64),90)
    for x,y in [(90,-220),(1250,-220),(920,320),(1930,-235)]:
        mesh('路灯','/Game/ArtAsset/Scene/Props/SM_SkyCity_Lantern',(x,y,8),(.82,.82,.82))

def dress_floor(cloud):
    meadow=load('/Game/ArtAsset/Environment/PainterlyGrass/Materials/Instances/MI_Pampas_Ground')
    mesh('谷底草原',platform,(4400,900,-1130),(7.8,6.5,1),material=meadow)
    river='/Game/ArtAsset/EchoesDemo/Meshes/SM_VFX_AqueducWaterPlane_01_aee821e6de81'
    water=load('/Game/FluidNinjaLive/UseCases/017_RiverAndLandscape/MaterialsWaterWorldSpace/MI_Water_River1_Clear')
    # Use a level-oriented surface from the project's river art.
    from math import atan2,degrees
    for j,(a,b) in enumerate([((-3000,1850),(2900,1900)),((2900,1900),(7600,2900)),((7600,2900),(12800,6000))]):
        dx,dy=b[0]-a[0],b[1]-a[1]
        surface=load(river);bounds=surface.get_bounds()
        thick_axis=min(range(3),key=lambda i:bounds.box_extent.to_tuple()[i])
        dims=bounds.box_extent.to_tuple()
        scales=[1.,1.,1.];flat=[i for i in range(3) if i!=thick_axis]
        scales[flat[0]]=math.hypot(dx,dy)/max(1,2*dims[flat[0]])
        scales[flat[1]]=360/max(1,2*dims[flat[1]])
        rot=u.Rotator(roll=90 if thick_axis==1 else 0,pitch=90 if thick_axis==0 else 0,yaw=degrees(atan2(dy,dx)))
        z=5 if j==0 else -1030
        actor=mesh('河湾水面',river,(0,0,z),scales,material=water)
        actor.set_actor_rotation(rot,False)
        center,_=actor.get_actor_bounds(False)
        actor.set_actor_location(actor.get_actor_location()+u.Vector((a[0]+b[0])/2,(a[1]+b[1])/2,z)-center,False,True)
    house('旧厨房',4000,-1050,1.05)
    mesh('营火旁行装',medieval+'SM_SingleCret',(2640,-305,0),(.75,.75,.75))
    mesh('营火围石',dais,(2560,-300,0),(.30,.30,.24))
    for key,x,y in [('采集灌丛',820,245),('旧营地灌丛',3690,-530)]:
        mesh(key,medieval+'SM_Bushes_01',(x,y,0),(.48,.48,.48))
    for i,(x,y) in enumerate([(3650,-530),(3820,-515),(5250,500)]):
        mesh('旅行行李',medieval+'SM_SingleCret',(x,y,0),(.75,.75,.75),yaw=32*i)
    mesh('遗迹钱匣',medieval+'SM_SingleCret',(4980,-780,0),(.55,.55,.55))
    mesh('木路标',medieval+'SM_RoadSign',(4240,-655,0),(.75,.75,.75))
    house('行商驿铺',2920,840,.72)
    for x,y in [(7200,4200),(7900,5200),(8100,4500),(10200,6200)]:
        a=house('河湾村舍',x,y,.95);a.set_actor_location(u.Vector(x,y,-1130),False,True)
    mesh('谷桥','/Game/Journey/Tianqiong/SM_JourneyBridge',(3070,1900,7),(.75,.75,.75),90)
    for i,(x,y,scale) in enumerate([(9800,6100,5200),(-7300,10200,6100),(4500,-11000,5700),(17000,3400,6400)]):
        m='/Game/ArtAsset/Environment/PainterlyGrass/Meshes/DemoExtras/SM_Mountain_Base'
        e=load(m).get_bounds().box_extent;f=scale/max(e.x,e.y)
        mesh('远山',m,(x,y,-2200),(f,f,f*.75),i*78)
    for i in range(28):
        x=rng.uniform(400,6030);y=rng.choice([-1,1])*rng.uniform(290,790)
        mesh('道旁草花','/Game/ArtAsset/Scene/Foliage/SM_SkyCity_WindFlower',(x,y,0),(.9,.9,.9),rng.randrange(360))
    # Meshes retain their authored UVs and material slots; only the cloud uses an invisible raymarch volume boundary.
    for asset,x,y,z,scale,angle in [(dais,0,0,-12,(.96,.96,.55),0),(medieval+'SM_Fence',-140,0,85,(.85,.96,.85),0),(medieval+'SM_Fence',140,0,85,(.85,.96,.85),0),(medieval+'SM_Fence',0,-123,85,(.85,1,.85),90)]:
        a=mesh('升降台组件',asset,(x,y,z+5200),scale,angle,movable=True)
        a.set_editor_property('tags',['ExpeditionCage',str(z)])
    for x,y,z in [(250,100,5000),(-220,-100,3850),(150,220,3000),(-850,1500,4700),(2300,-1200,3800)]:
        mesh('体积云边界',cube,(x,y,z),(22,18,8),material=cloud)
def run():
    assert not levels.is_in_play_in_editor()
    for level in (CITY,FLOOR):
        if not lib.does_asset_exist(level):assert levels.new_level(level);assert levels.save_current_level()
    mode_path=BASE+'/BP_ExpeditionArcherMode'
    if not lib.does_asset_exist(mode_path):
        mode=lib.duplicate_asset('/Game/Blueprints/BP_AscendGameMode',mode_path)
        mode_class=lib.load_blueprint_class(mode_path)
        u.get_default_object(mode_class).set_editor_property('default_pawn_class',lib.load_blueprint_class('/Game/Blueprints/BP_AscendArcher'))
        u.BlueprintEditorLibrary.compile_blueprint(mode);assert lib.save_loaded_asset(mode)
    cloud=cloud_material()
    for dest,dungeon in [(CITY,False),(FLOOR,True)]:
        assert levels.load_level(dest)
        existing=actors.get_all_level_actors()
        if any(isinstance(a,u.AscendExpedition) for a in existing):
            if any(a.actor_has_tag('ExpeditionArtSetV2') for a in existing):continue
            for a in existing:
                if isinstance(a,u.StaticMeshActor) and str(a.get_folder_path())=='First Expedition':
                    actors.destroy_actor(a)
            if dungeon:dress_floor(cloud)
            else:dress_city()
            director=next(a for a in existing if isinstance(a,u.AscendExpedition))
            director.set_editor_property('tags',list(director.tags)+['ExpeditionArtSetV2'])
            assert levels.save_current_level()
            continue
        world=u.get_editor_subsystem(u.UnrealEditorSubsystem).get_editor_world()
        world.get_world_settings().set_editor_property('default_game_mode',lib.load_blueprint_class(mode_path))
        director=spawn(u.AscendExpedition,'远征流程',(0,0,0))
        director.set_editor_property('dungeon',dungeon)
        director.set_editor_property('destination',load(CITY if dungeon else FLOOR))
        director.set_editor_property('enemy_class',lib.load_blueprint_class('/Game/Blueprints/AI/BP_Slime'))
        spawn(u.PlayerStart,'Archer 出生',(0,0,5300 if dungeon else 120))
        if not dungeon:
            dress_city()
            for key,title,x,y in [('Guild','冒险家协会',190,-220),('Shop','补给商摊',920,230),('Bank','冒险家银行',1250,-220),('Lift','下潜井口',2060,0)]:point(key,title,x,y)
        else:
            dress_floor(cloud)
            for key,title,x,y in [('Exit','撤离升降笼',0,0),('ReturnGate','旧闩门',260,-550),('Berry','野果丛',800,150),('Fight','风庭巡道',1610,-140),('Camp','旧营火',2560,-130),('Trader','行商',2850,440),('Squad','失联小队遗迹',3750,-280),('Gate','厨房后门',4250,-530),('Survey','深谷勘察点',6150,880),('LostCamp','废弃营地',5300,320),('Cache','遗迹钱袋',4980,-680)]:point(key,title,x,y)
            nav=spawn(u.NavMeshBoundsVolume,'地面导航',(2300,0,100))
            nav.set_actor_scale3d(u.Vector(54,30,8))
        director.set_editor_property('tags',['ExpeditionArtSetV2'])
        assert levels.save_current_level()
    assert levels.load_level(CITY)
    if not (lib.does_asset_exist(BASE+'/Art/DA_HarborMeadow') and lib.does_asset_exist(BASE+'/Art/DA_ValleyMeadow')):
        import runpy
        runpy.run_path(str(Path(__file__).with_name('SyncExpeditionSkyCityLook.py')))
run()
