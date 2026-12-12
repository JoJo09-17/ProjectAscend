"""Read the Manny FootIK graphs before changing the auxiliary IK root track."""
import json
from pathlib import Path
import unreal

report = {}
for path in ('/Game/Characters/Mannequins/Rigs/CR_Mannequin_BasicFootIK',
             '/Game/Characters/Mannequins/Rigs/CR_Mannequin_Procedural'):
    rig = unreal.load_asset(path)
    assert rig, path
    rows = []
    for graph in rig.get_all_models():
        for node in graph.get_nodes():
            pins = {pin.get_name(): pin.get_default_value() for pin in node.get_pins()}
            if any('ik_foot' in value or 'pelvis' in value or 'foot_' in value for value in pins.values()):
                rows.append({'graph': graph.get_name(), 'node': node.get_name(), 'class': node.get_class().get_name(), 'pins': pins})
    report[path] = rows
sequence = unreal.load_asset('/Game/Combat/Saber/Skills/Power/Manny/SaberPower_AS_Power_Attack_Seq')
for field in ('controller', 'data_model_interface'):
    try:
        report[field] = str(sequence.get_editor_property(field))
    except Exception as exc:
        report[field] = str(exc)
Path(unreal.Paths.project_saved_dir(), 'SaberPowerIKRigInspection.json').write_text(json.dumps(report, indent=2), encoding='utf-8')
print('SABER_POWER_IK_RIG_INSPECTED', report)
