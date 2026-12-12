"""Place the harbor's five existing selection stations and mark the boarding route."""
import unreal as u
level=u.get_editor_subsystem(u.LevelEditorSubsystem)
actors=u.get_editor_subsystem(u.EditorActorSubsystem)
assert not level.is_in_play_in_editor()
assert level.load_level('/Game/Expedition/Maps/L_SkyHarbor')
items=actors.get_all_level_actors()
terrain=next(a for a in items if isinstance(a,u.AscendJourneyTerrain))
spawn=next(a for a in items if isinstance(a,u.PlayerStart)).get_actor_location()
lift=next(a for a in items if isinstance(a,u.TargetPoint) and a.actor_has_tag('Lift')).get_actor_location()
for element,xy in [('Wind',(-750,-550)),('Thunder',(-900,-90)),('Water',(-730,410)),('Fire',(-260,660)),('Earth',(210,700))]:
    cls=u.EditorAssetLibrary.load_blueprint_class('/Game/Blueprints/Elements/BP_ElementCrystal_'+element)
    if any(a.get_class()==cls for a in items):continue
    ground=terrain.find_ground_location(spawn+u.Vector(*xy,0))
    assert ground is not None,element
    crystal=actors.spawn_actor_from_class(cls,ground+u.Vector(0,0,2))
    crystal.set_actor_label('Harbor_Crystal_'+element)
    crystal.set_folder_path('Expedition/Harbor Crystals')
entry=next(a for a in items if a.get_actor_label()=='井口门架').get_actor_location()
dock_text=next(a for a in items if isinstance(a,u.TextRenderActor) and (a.get_actor_location()-lift).length()<180)
sign=next((a for a in items if a.actor_has_tag('HarborLiftSign')),None)
if not sign:
    sign=actors.spawn_actor_from_class(u.TextRenderActor,entry+u.Vector(0,180,175))
    sign.tags=['HarborLiftSign']
    sign.set_actor_label('Harbor_LiftDirections')
    sign.set_folder_path('Expedition/Harbor Lift')
for a,txt in [(sign,'下潜升降梯　沿栈桥直行 29 米'),(dock_text,'乘梯下潜　[F / A]')]:
    a.set_actor_rotation(u.Rotator(pitch=55,yaw=180),False)
    c=a.get_component_by_class(u.TextRenderComponent)
    c.set_text(u.Text(txt));c.set_world_size(28)
    c.set_horizontal_alignment(u.HorizTextAligment.EHTA_CENTER)
assert level.save_current_level()
