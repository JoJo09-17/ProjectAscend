"""Prepare the standalone demo in a separate commandlet, not in an active editor."""
import unreal
destination='/Game/FluidNinjaLive/Cpp/EditorPreview/NinjaLive_EditorPreview'
if not unreal.EditorAssetLibrary.does_asset_exist(destination):
    assert unreal.EditorAssetLibrary.make_directory('/Game/FluidNinjaLive/Cpp/EditorPreview')
    world=unreal.EditorLoadingAndSavingUtils.load_map('/Game/FluidNinjaLive/Cpp/Performance/Perf_NinjaLive1_Native')
    assert world
    assert unreal.EditorLoadingAndSavingUtils.save_map(world,destination)
