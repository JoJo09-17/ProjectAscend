"""Probe whether the upgrade/versioning stack-authoring objects are reachable at edit time."""
import unreal

names = [n for n in dir(unreal) if 'Upgrade' in n or 'Conversion' in n
         or 'Clipboard' in n or 'Version' in n]
unreal.log('[classes] ' + ', '.join(sorted(names)))

for cls_name in ('UpgradeNiagaraScriptResults',
                 'NiagaraScriptConversionContext',
                 'NiagaraScriptConversionContextInput',
                 'NiagaraClipboardEditorScriptingUtilities'):
    cls = getattr(unreal, cls_name, None)
    if cls is None:
        unreal.log('[absent] {}'.format(cls_name))
        continue
    methods = [m for m in dir(cls) if not m.startswith('_')]
    unreal.log('[class] {} -> {}'.format(cls_name, ', '.join(sorted(methods))))
    # can we construct one?
    try:
        inst = cls()
        unreal.log('[constructed] {}'.format(cls_name))
    except Exception as exc:
        unreal.log('[not-constructible] {} : {}'.format(cls_name, exc))

# Is there any editor-subsystem / library that hands out such an object?
subsys_names = [n for n in dir(unreal) if n.endswith('Subsystem') and 'Niagara' in n]
unreal.log('[niagara-subsystems] ' + ', '.join(sorted(subsys_names)))

# The real question: can Python reach the emitter's script stack at all?
sys_asset = unreal.EditorAssetLibrary.load_asset(
    '/Game/FluidNinjaLive/PanelSpace/NS_Bonfire1_PanelSpace')
unreal.log('[system] {}'.format(sys_asset))
if sys_asset:
    attrs = [a for a in dir(sys_asset) if 'emitter' in a.lower() or 'stack' in a.lower()]
    unreal.log('[system-emitter-attrs] ' + ', '.join(sorted(attrs)))
    try:
        handles = sys_asset.get_editor_property('emitter_handles')
        unreal.log('[handles] count={}'.format(len(handles)))
        if handles:
            h = handles[0]
            unreal.log('[handle-attrs] ' + ', '.join(
                sorted(a for a in dir(h) if not a.startswith('_'))))
    except Exception as exc:
        unreal.log('[handles-error] {}'.format(exc))

unreal.log('[done] ProbeUpgradePath')
