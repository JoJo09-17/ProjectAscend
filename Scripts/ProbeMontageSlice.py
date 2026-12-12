import unreal
m=unreal.load_asset('/Game/ArtAsset/Character/HellGirl/Gameplay/Animations/HellGirl_AM_Manny_Saber_KatanaV02_Light01_03')
print('MONTAGE',m.get_play_length())
print('SLOT_METHODS',[n for n in dir(m) if 'slot' in n.lower() or 'segment' in n.lower()])
for prop in ('slot_anim_tracks','slot_anim_track','composite_sections'):
 try: print('PROP',prop,m.get_editor_property(prop))
 except Exception as e: print('ERR',prop,e)
print('DOC',unreal.AnimSegment.__doc__)
