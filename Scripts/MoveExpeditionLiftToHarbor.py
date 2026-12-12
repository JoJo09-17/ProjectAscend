import unreal as u
l=u.get_editor_subsystem(u.LevelEditorSubsystem)
a=u.get_editor_subsystem(u.EditorActorSubsystem)
city='/Game/Expedition/Maps/L_SkyHarbor'
floor='/Game/Expedition/Maps/L_TianqiongExpedition'
assert not l.is_in_play_in_editor() and l.load_level(city)
def configure_harbor():
    if any(v.actor_has_tag('LiftLanding') for v in a.get_all_level_actors()):return
    world=u.get_editor_subsystem(u.UnrealEditorSubsystem).get_editor_world()
    lift=next(v for v in a.get_all_level_actors() if isinstance(v,u.TargetPoint) and v.actor_has_tag('Lift'))
    dock=u.Vector(3850,0,20)
    if not any(v.actor_has_tag('HarborDescent') for v in a.get_all_level_actors()):
        source_world=u.load_asset(floor)
        source=[v for v in u.GameplayStatics.get_all_actors_of_class(source_world,u.StaticMeshActor)
                if v.actor_has_tag('ExpeditionCage') or v.get_actor_label().startswith(('体积云边界','谷底草原','远山','河湾水面','河湾村舍'))]
        assert sum(v.actor_has_tag('ExpeditionCage') for v in source)==4
        assert sum(v.get_actor_label().startswith('体积云边界') for v in source)==5
        for v in source:
            shift=dock-u.Vector(0,0,5200)
            if v.actor_has_tag('DescentBackdropOutsideMaze'):
                shift.y+=-24000 if v.get_actor_location().y>0 else 24000
            clone=a.duplicate_actors([v],world,shift)[0]
            clone.set_folder_path('Expedition/Harbor Lift')
            clone.tags=list(clone.tags)+['HarborDescent']
        for v in a.get_all_level_actors():
            if isinstance(v,u.TextRenderActor) and (v.get_actor_location()-lift.get_actor_location()).length()<150:
                v.set_actor_location(v.get_actor_location()+dock-lift.get_actor_location(),False,True)
        lift.set_actor_location(dock,False,True)
        # Connect the existing boarding plaza to a shaft outside the island mesh.
        bridge=u.load_asset('/Game/Journey/Tianqiong/SM_JourneyBridge')
        deck=a.spawn_actor_from_class(u.StaticMeshActor,u.Vector())
        deck.set_actor_label('Harbor_LiftBoardwalk')
        deck.set_folder_path('Expedition/Harbor Lift')
        comp=deck.static_mesh_component
        comp.set_static_mesh(bridge)
        ext=bridge.get_bounds().box_extent
        along_x=ext.x>=ext.y
        deck.set_actor_rotation(u.Rotator(yaw=0 if along_x else 90),False)
        deck.set_actor_scale3d(u.Vector((1620 if along_x else 280)/(2*ext.x),(280 if along_x else 1620)/(2*ext.y),.46))
        center,b=deck.get_actor_bounds(False)
        deck.set_actor_location(deck.get_actor_location()+u.Vector(2890,0,14)-center,False,True)
        comp.set_collision_enabled(u.CollisionEnabled.NO_COLLISION)
        support=a.spawn_actor_from_class(u.StaticMeshActor,u.Vector(2890,0,7))
        support.set_actor_label('Harbor_BoardwalkCollision')
        support.set_folder_path('Expedition/Harbor Lift')
        support.static_mesh_component.set_static_mesh(u.load_asset('/Engine/BasicShapes/Cube'))
        support.set_actor_scale3d(u.Vector(16.24,2.8,.16))
        support.static_mesh_component.set_collision_profile_name('BlockAll')
        support.set_actor_hidden_in_game(True)
        assert l.save_current_level()
    # The game camera sits behind the rider on -X. Approach along Y so the
    # boardwalk never passes between the camera and the descending platform.
    new_dock=u.Vector(2060,2900,20)
    delta=new_dock-lift.get_actor_location()
    for item in a.get_all_level_actors():
        pos=item.get_actor_location()
        if item.actor_has_tag('HarborDescent') or (isinstance(item,u.TextRenderActor) and (pos-lift.get_actor_location()).length()<150):
            item.set_actor_location(pos+delta,False,True)
    lift.set_actor_location(new_dock,False,True)
    dock=new_dock
    items=a.get_all_level_actors()
    deck=next(item for item in items if item.get_actor_label()=='Harbor_LiftBoardwalk')
    support=next(item for item in items if item.get_actor_label()=='Harbor_BoardwalkCollision')
    along_x=deck.static_mesh_component.static_mesh.get_bounds().box_extent.x>=deck.static_mesh_component.static_mesh.get_bounds().box_extent.y
    ext=deck.static_mesh_component.static_mesh.get_bounds().box_extent
    deck.set_actor_rotation(u.Rotator(yaw=90 if along_x else 0),False)
    deck.set_actor_scale3d(u.Vector((2750 if along_x else 280)/(2*ext.x),(280 if along_x else 2750)/(2*ext.y),.46))
    center,_=deck.get_actor_bounds(False)
    deck.set_actor_location(deck.get_actor_location()+u.Vector(2060,1375,14)-center,False,True)
    support.set_actor_scale3d(u.Vector(2.8,27.52,.16))
    support.set_actor_location(u.Vector(2060,1375,7),False,True)
    houses=sorted([v for v in items if v.actor_has_tag('HarborDescent') and v.get_actor_label().startswith('河湾村舍')],key=lambda v:v.get_actor_label())
    for house,(dx,dy) in zip(houses,[(600,280),(1110,730),(250,890),(1550,40)]):
        house.set_actor_location(dock+u.Vector(dx,dy,-8240),False,True)
    for v in items:
        if not v.actor_has_tag('HarborDescent'):continue
        name=v.get_actor_label()
        pos=v.get_actor_location()
        if name.startswith('谷底草原'):
            v.set_actor_location(u.Vector(pos.x,pos.y,dock.z-8240),False,True)
        elif name.startswith('河湾水面'):
            center,_=v.get_actor_bounds(False)
            river_index=int(name[-1])-1 if name[-1].isdigit() else 0
            dx,dy=[(-500,-800),(4800,-275),(9700,1775)][river_index]
            v.set_actor_location(pos+dock+u.Vector(dx,dy,-8230)-center,False,True)
    cages=[v for v in a.get_all_level_actors() if v.actor_has_tag('ExpeditionCage')]
    assert len(cages)==4
    base=next(v for v in cages if str(v.tags[1])=='-12')
    for prop in a.get_all_level_actors():
        if prop.actor_has_tag('HarborDescent') and prop!=base:
            prop.set_actor_enable_collision(False)
        if prop.get_actor_label().startswith('体积云边界') and prop.get_actor_location().z > -400:
            prop.set_actor_location(prop.get_actor_location()-u.Vector(0,0,440),False,True)
    base.set_actor_enable_collision(True)
    base.static_mesh_component.set_collision_profile_name('BlockAll')
    c,e=base.get_actor_bounds(False)
    target=dock-u.Vector(0,0,e.z)
    base.set_actor_location(base.get_actor_location()+target-c,False,True)
    assert l.save_current_level()
configure_harbor()
import gc
gc.collect()
assert l.load_level(floor)
def clean_floor():
    for v in a.get_all_level_actors():
        if isinstance(v,u.PlayerStart) and v.get_actor_location().z>5000:
            v.set_actor_location(u.Vector(0,0,112),False,True)
        if v.actor_has_tag('ExpeditionCage') or v.actor_has_tag('ExpeditionCloudHorizon') or v.get_actor_label().startswith(('体积云边界','谷底草原','远山','河湾水面','河湾村舍')):
            assert a.destroy_actor(v)
clean_floor()
gc.collect()
assert l.save_current_level() and l.load_level(city)
