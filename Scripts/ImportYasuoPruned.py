"""Import the pruned mesh at the original path, then wire and verify assets."""
import json
from pathlib import Path
import runpy

project = Path(__file__).resolve().parents[1]
scripts = Path(__file__).parent
for script_name, report_name in [
    ('ImportYasuo.py', 'YasuoImportReport.json'),
    ('SetupYasuoMaterials.py', 'YasuoMaterialsReport.json'),
    ('VerifyYasuoUE.py', 'YasuoVerifyReport.json'),
]:
    runpy.run_path(str(scripts / script_name))
    report = json.loads((project / 'Saved' / report_name).read_text(encoding='utf-8'))
    assert report['status'] == 'complete', (script_name, report.get('traceback'))
print('YASUO_PRUNED_IMPORT_COMPLETE')
