import unreal
root='/Game/ArtAsset/Character/Monster/T3/Elemental_Dragon/Materials/'
for path in ['Toon/MI_El_Toon_Ice','Toon/MI_El_Toon_Crystal','PolyArt/MI_El_PA_WhiteGold']:
    a=unreal.load_asset(root+path)
    print(path,'VECTORS',list(unreal.MaterialEditingLibrary.get_vector_parameter_names(a)),'TEXTURES',list(unreal.MaterialEditingLibrary.get_texture_parameter_names(a)))
