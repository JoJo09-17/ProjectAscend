"""Apply career mechanics once to existing managed scrolls, keeping IDs, ownership and level thresholds."""
import json, runpy
from pathlib import Path
import unreal
root=Path(unreal.Paths.project_dir())
folder=root/'Source/ProjectAscend/Combat/Magic'
base=runpy.run_path(str(folder/'ScrollCatalogData.py'))['SCROLLS']
overrides=runpy.run_path(str(folder/'ProfessionScrollData.py'))['build_overrides'](base)
catalog=unreal.load_asset('/Game/Combat/Magic/DA_MagicScrollCatalog')
report=[]
for row in base:
    scroll=catalog.find_scroll(row['spell_id'])
    assert scroll
    if not scroll.get_path_name().startswith('/Game/Combat/Magic/'+row['asset']+'.'):
        unreal.log('Preserving custom scroll override: '+scroll.get_path_name())
        continue
    if scroll.get_editor_property('profession_revision')<1:
        for key,value in overrides[row['spell_id']].items():
            if key=='profession':value=getattr(unreal.AscendScrollProfession,value)
            elif key=='execution':value=getattr(unreal.AscendScrollExecution,value)
            scroll.set_editor_property(key,value)
        assert scroll.is_valid_definition(),row['spell_id']
        assert unreal.EditorAssetLibrary.save_loaded_asset(scroll)
    report.append(dict(id=row['spell_id'],name=str(scroll.get_editor_property('display_name')),
        profession=str(scroll.get_editor_property('profession')),execution=str(scroll.get_editor_property('execution'))))
assert catalog.is_valid_catalog()
(root/'Saved/ProfessionScrolls.json').write_text(json.dumps(report,ensure_ascii=False,indent=2),encoding='utf8')
unreal.log('PROFESSION_SCROLLS_CONFIGURED '+str(len(report)))
