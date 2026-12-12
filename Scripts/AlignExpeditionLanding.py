"""Align the harbor lift with the expedition floor using the dungeon entrance as world datum."""
import unreal as u

levels=u.get_editor_subsystem(u.LevelEditorSubsystem)
actors=u.get_editor_subsystem(u.EditorActorSubsystem)
city='/Game/Expedition/Maps/L_SkyHarbor'
floor='/Game/Expedition/Maps/L_TianqiongExpedition'
assert not levels.is_in_play_in_editor()
cube=u.load_asset('/Engine/BasicShapes/Cube')
category='Expedition/Lift Landing'
def own(a,label):
    a.tags=list(a.tags)+['ExpeditionLandingArt']
    a.set_actor_label(label)
    a.set_folder_path(category)
    return a
def clear_generated():
    for a in actors.get_all_level_actors():
        if a.actor_has_tag('ExpeditionLandingArt'):assert actors.destroy_actor(a)
def block(label,center,size,material):
    a=own(actors.spawn_actor_from_class(u.StaticMeshActor,u.Vector(*center)),label)
    a.static_mesh_component.set_static_mesh(cube)
    a.static_mesh_component.set_material(0,material)
    a.set_actor_scale3d(u.Vector(*(v/100 for v in size)))
    a.set_actor_enable_collision(False)
    return a
def capture(a):
    c=a.static_mesh_component
    return (a.get_actor_label(),a.get_actor_location(),a.get_actor_rotation(),a.get_actor_scale3d(),
            c.static_mesh,[c.get_material(i) for i in range(c.get_num_materials())])
def place(record,offset,solid=False):
    name,pos,rot,scale,mesh,materials=record
    a=own(actors.spawn_actor_from_class(u.StaticMeshActor,pos+offset,rot),name+'_Landing')
    c=a.static_mesh_component
    c.set_static_mesh(mesh)
    for i,m in enumerate(materials):
        if m:c.set_material(i,m)
    a.set_actor_scale3d(scale)
    if solid:c.set_collision_profile_name('BlockAll')
    else:a.set_actor_enable_collision(False)
    return a
assert levels.load_level(floor)
def entry():
    clear_generated()
    items=actors.get_all_level_actors()
    f=next(a for a in items if a.get_actor_label()=='Blockout_Room_0_1_Floor')
    ctr,ext=f.get_actor_bounds(False)
    ground=ctr.z+ext.z
    anchor=next(a for a in items if isinstance(a,u.TargetPoint) and a.actor_has_tag('Exit')).get_actor_location()
    mesh_records=[]
    for a in items:
        if not isinstance(a,u.StaticMeshActor) or not a.actor_has_tag('ExpeditionMazeWall'):continue
        c,e=a.get_actor_bounds(False)
        if abs(c.x-ctr.x)<=ext.x+8 and abs(c.y-ctr.y)<=ext.y+8:
            mesh_records.append(capture(a))
    return u.Vector(anchor.x,anchor.y,ground+16),mesh_records
landing,room=entry()
assert levels.load_level(city)
def harbor():
    clear_generated()
    items=actors.get_all_level_actors()
    lift=next(a for a in items if isinstance(a,u.TargetPoint) and a.actor_has_tag('Lift'))
    top=landing+u.Vector(0,0,10800)
    delta=top-lift.get_actor_location()
    for a in items:
        # Transform the authored harbor as a unit, including terrain, spawn, NPC stations and cloud volumes.
        if a.get_attach_parent_actor() or not a.root_component:continue
        if isinstance(a,(u.StaticMeshActor,u.TextRenderActor,u.TargetPoint,u.PlayerStart,u.AscendJourneyTerrain)) or a.actor_has_tag('ExpeditionSkyCityLook'):
            if delta.length()>0.1:
                a.set_actor_location(a.get_actor_location()+delta,False,True)
    # Keep the fog layer at valley elevation rather than filling the shaft with the harbor fog.
    lighting=next(v for v in items if isinstance(v,u.AscendLevelVisuals))
    pos=lighting.get_actor_location()
    lighting.set_actor_location(u.Vector(pos.x,pos.y,0),False,True)
    assert (lift.get_actor_location()-top).length()<1
    terrain=next(v for v in items if isinstance(v,u.AscendJourneyTerrain))
    # The original landscape has a solid-colored sky plane behind the island.
    # This ride traverses that elevation and already has its own volumetric clouds.
    for c in terrain.get_components_by_class(u.PrimitiveComponent):
        if c.get_name() in ('CloudSeaVisualOnly','DistantCloudBanks'):
            c.set_editor_property('visible',False)
            c.set_editor_property('hidden_in_game',True)
    endpoint=own(actors.spawn_actor_from_class(u.TargetPoint,landing),'Lift_Landing')
    endpoint.tags=['LiftLanding','ExpeditionLandingArt']
    grid=u.load_asset('/Game/SkyCity/Blockout/MI_DevelopmentGrid')
    for r in room:place(r,u.Vector())
    meadow=next(a for a in items if a.get_actor_label().startswith('谷底草原'))
    # Cut an open shaft through the valley surface; the car never passes through a solid backdrop.
    center,ext=meadow.get_actor_bounds(False)
    meadow.set_actor_hidden_in_game(True)
    z=center.z+ext.z
    mat=meadow.static_mesh_component.get_material(0)
    hole=1180
    for label,x0,x1,y0,y1 in [('West',-15000,-hole,-14000,14000),('East',hole,17000,-14000,14000),
                               ('South',-hole,hole,-14000,-hole),('North',-hole,hole,hole,14000)]:
        block('Valley_'+label,((x0+x1)/2,(y0+y1)/2,z-25),(x1-x0,y1-y0,50),mat)
    for a in items:
        if a.get_actor_label().startswith(('河湾村舍','河湾水面')) and not a.actor_has_tag('OutsideLandingShaft'):
            a.set_actor_location(a.get_actor_location()+u.Vector(2200,2100,0),False,True)
            a.tags=list(a.tags)+['OutsideLandingShaft']
    for axis in range(2):
        for sign in (-1,1):
            h=z-900
            x,y=(sign*(hole+30),0) if axis==0 else (0,sign*(hole+30))
            block('Lift_ShaftWall',(x,y,900+h/2),(60,hole*2,h) if axis==0 else (hole*2,60,h),grid)
    car=[capture(a) for a in items if a.actor_has_tag('ExpeditionCage')]
    assert len(car)==4 and levels.save_current_level()
    return car
car=harbor()
assert levels.load_level(floor)
def finish():
    for index,record in enumerate(car):
        a=place(record,u.Vector(0,0,-10800))
        # Select the horizontal deck by geometry rather than localized actor labels.
        _,extent=a.get_actor_bounds(False)
        if extent.z<15:
            a.static_mesh_component.set_collision_profile_name('BlockAll')
            a.set_actor_enable_collision(True)
    start=next(a for a in actors.get_all_level_actors() if isinstance(a,u.PlayerStart))
    start.set_actor_location(landing+u.Vector(0,0,96),False,True)
    assert levels.save_current_level()
finish()
assert levels.load_level(city)
