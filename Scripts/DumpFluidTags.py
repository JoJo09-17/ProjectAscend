"""dump FluidNinja 组件的全部相关属性 + 场景里所有 Actor 的 tag。

    python Scripts/RunEditorPython.py Scripts/DumpFluidTags.py
"""
import json
from pathlib import Path

import unreal

editor = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
report = {}

KEY = ('input', 'output', 'tag', 'trace', 'mesh', 'render', 'material', 'enable',
       'mode', 'paint', 'feed', 'apply', 'rt', 'texture', 'resolution', 'buffer')

w = editor.get_game_world()
report['in_pie'] = w is not None

if w:
    for actor in unreal.GameplayStatics.get_all_actors_of_class(w, unreal.Actor):
        try:
            comps = list(actor.get_components_by_class(unreal.ActorComponent)) or []
        except Exception:  # noqa: BLE001
            continue
        for comp in comps:
            if 'FluidNinja' not in comp.get_class().get_name():
                continue
            props = {}
            for name in dir(comp):
                if name.startswith('_') or not any(k in name.lower() for k in KEY):
                    continue
                try:
                    value = comp.get_editor_property(name)
                except Exception:  # noqa: BLE001
                    continue
                if isinstance(value, (list, tuple)):
                    if len(value) == 0:
                        continue
                    props[name] = [str(v) for v in value]
                elif value is None:
                    continue
                elif isinstance(value, (bool, int, float, str)):
                    props[name] = value
                else:
                    props[name] = str(value)[:120]
            report['fluid_component_props'] = props
            report['owner'] = comp.get_outer().get_name() if comp.get_outer() else None

    # 场景里所有 Actor 的名字 + tags（找谁会被套上输出材质）
    actors = []
    for actor in unreal.GameplayStatics.get_all_actors_of_class(w, unreal.Actor):
        try:
            tags = [str(t) for t in actor.get_editor_property('tags')]
        except Exception:  # noqa: BLE001
            tags = []
        comp_tags = {}
        try:
            for c in list(actor.get_components_by_class(unreal.ActorComponent)) or []:
                try:
                    ct = [str(t) for t in c.get_editor_property('component_tags')]
                except Exception:  # noqa: BLE001
                    ct = []
                if ct:
                    comp_tags[c.get_name()] = ct
        except Exception:  # noqa: BLE001
            pass
        if tags or comp_tags or 'Ninja' in actor.get_name() or 'Fluid' in actor.get_name():
            actors.append({'actor': actor.get_name(),
                           'class': actor.get_class().get_name(),
                           'tags': tags,
                           'component_tags': comp_tags})
    report['tagged_actors'] = actors

Path(unreal.Paths.project_saved_dir(), 'BonfireTags.json').write_text(
    json.dumps(report, indent=2, ensure_ascii=False))
unreal.log('BONFIRE_TAGS ' + json.dumps(report, ensure_ascii=False))
