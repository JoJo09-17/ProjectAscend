"""What the skill buttons actually trigger: dump the player's granted abilities and input tags."""
import unreal, json
from pathlib import Path

report = {}
bp = unreal.load_asset('/Game/Blueprints/BP_AscendPlayerCharacter')
report['bp'] = bp.get_path_name() if bp else None
cdo = unreal.get_default_object(bp.generated_class()) if bp else None
ability_set = cdo.get_editor_property('ability_set') if cdo else None
report['ability_set'] = ability_set.get_path_name() if ability_set else None


def definition_row(definition):
    row = {'definition': definition.get_name()}
    try:
        row['ability'] = definition.get_editor_property('ability').get_name()
    except Exception:
        row['ability'] = None
    try:
        fragments = definition.get_editor_property('fragments')
        row['input_tags'] = [str(f.get_editor_property('input_tag')) for f in fragments
                             if 'InputBinding' in f.get_class().get_name()]
    except Exception as error:
        row['input_tags'] = f'<{error}>'
    return row


if ability_set:
    report['definitions'] = [definition_row(d) for d in ability_set.get_editor_property('granted_gameplay_abilities')]
    report['default_abilities'] = [
        {'ability': e.get_editor_property('ability').get_name() if e.get_editor_property('ability') else None,
         'input_tag': str(e.get_editor_property('input_tag'))}
        for e in ability_set.get_editor_property('granted_default_gameplay_abilities')]

Path(unreal.Paths.project_saved_dir(), 'PlayerAbilityInputTags.json').write_text(json.dumps(report, indent=2))
unreal.log('PLAYER_ABILITY_INPUT_TAGS_DONE')
