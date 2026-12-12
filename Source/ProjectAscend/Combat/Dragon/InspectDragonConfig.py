import unreal
ref=unreal.get_default_object(unreal.EditorAssetLibrary.load_blueprint_class('/Game/Blueprints/AI/BP_Saber'))
a=ref.get_editor_property('ability_set')
for p in ['granted_gameplay_abilities','granted_default_gameplay_abilities','granted_gameplay_effects','granted_attributes','granted_attribute_initializers']:
    print(p,a.get_editor_property(p))
print('WIDGET_PARENT',unreal.load_class(None,'/Game/UI/WBP_WorldHealthBar.WBP_WorldHealthBar_C').get_super_class() if hasattr(unreal.Class,'get_super_class') else unreal.get_default_object(unreal.load_class(None,'/Game/UI/WBP_WorldHealthBar.WBP_WorldHealthBar_C')))
for c in [ref.get_component_by_class(unreal.AscendCombatFeedbackComponent),ref.get_component_by_class(unreal.AscendEnergyComponent)]:
    for p in ['profile','energy_profile','drops_energy_on_death','can_absorb_energy']:
        try: print(c.get_name(),p,c.get_editor_property(p))
        except: pass
print('COMBAT_STYLE',list(unreal.AscendCombatProfileStyle))
for x in a.get_editor_property('granted_default_gameplay_abilities'): print('ABILITY',x.get_editor_property('ability'))
for x in a.get_editor_property('granted_attribute_initializers'): print('INIT',x.get_editor_property('attribute_tag'),x.get_editor_property('base_value'))
w=unreal.get_default_object(unreal.load_class(None,'/Game/UI/WBP_WorldHealthBar.WBP_WorldHealthBar_C'))
print('SHARED_WIDGET',isinstance(w,unreal.AscendAbilitySystemWidget))
