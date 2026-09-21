"""保存全部并关闭编辑器（等价于 Scripts/SaveAndCloseEditor.py 的轻量版，供本脚本内联调用）。

    python Scripts/RunEditorPython.py Scripts/SaveAll.py
"""
import unreal

ok = unreal.EditorLoadingAndSavingUtils.save_dirty_packages(True, True)
dirty_content = unreal.EditorLoadingAndSavingUtils.get_dirty_content_packages()
dirty_maps = unreal.EditorLoadingAndSavingUtils.get_dirty_map_packages()
unreal.log('[SaveAll] saved={} dirty_content={} dirty_maps={}'.format(
    ok, len(dirty_content), len(dirty_maps)))
unreal.log('SAVE_ALL_DONE')
