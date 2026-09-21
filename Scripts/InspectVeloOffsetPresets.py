"""Read-only: scan presets for non-zero VeloOffsetX/Y and surface author metadata, to infer the semantic."""
import unreal

registry = unreal.AssetRegistryHelpers.get_asset_registry()
assets = registry.get_assets_by_path('/Game/FluidNinjaLive/Presets', recursive=True)
rows = []
for data in assets:
    path = str(data.package_name)
    asset = unreal.load_asset(path)
    if asset is None:
        continue
    cls = asset.get_class().get_name()
    if 'FluidNinjaPresetAsset' not in cls:
        continue
    try:
        ox = float(asset.get_editor_property('VeloOffsetX'))
        oy = float(asset.get_editor_property('VeloOffsetY'))
        strength = float(asset.get_editor_property('VeloStrength'))
        meta = str(asset.get_editor_property('MetaData'))
    except Exception:  # noqa: BLE001
        continue
    rows.append((path.split('/')[-1], ox, oy, strength, meta))

rows.sort(key=lambda r: -(abs(r[1]) + abs(r[2])))
print(f'total preset assets scanned: {len(rows)}')
print(f'presets with non-zero VeloOffsetX/Y: {sum(1 for r in rows if abs(r[1]) > 1e-9 or abs(r[2]) > 1e-9)}')
print('\n--- top 15 by |VeloOffsetX|+|VeloOffsetY| ---')
for name, ox, oy, strength, meta in rows[:15]:
    print(f'  {name:<44} X={ox:<10.4f} Y={oy:<10.4f} VeloStrength={strength:<8.4f} meta={meta[:70]!r}')

print('\n--- any metadata mentioning offset/wind/flow/drift ---')
hit = 0
for name, ox, oy, strength, meta in rows:
    low = meta.lower()
    if any(word in low for word in ('offset', 'wind', 'flow', 'drift', 'push', 'current')):
        print(f'  {name}: {meta[:200]!r}')
        hit += 1
        if hit >= 12:
            break
if hit == 0:
    print('  <none>')
