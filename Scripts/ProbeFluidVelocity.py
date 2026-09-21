"""Read the fluid's velocity/density buffers and the Niagara capture RT during PIE, as raw float values.

Answers with numbers instead of eyeballing MI_VelocityBuffer:
  1. does the Niagara capture actually write velocity (RG) into its RT, and at what magnitude
  2. how does that compare with the velocity the simulation ends up with

Run while PIE is active. Writes Saved/FluidNinjaVelocityProbe.json.
"""
import json
from pathlib import Path

import unreal

editor = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
level_editor = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)

report = {'in_pie': False, 'components': [], 'read_errors': []}
STRIDE_TARGET = 64  # subsample to roughly 64x64 stats

# Optional one-shot action, same convention as the other PIE probes: write the word into
# Saved/FluidProbeAction.txt before invoking; 'clear' empties the capture RT first.
action_file = Path(unreal.Paths.project_saved_dir(), 'FluidProbeAction.txt')
action = action_file.read_text().strip() if action_file.exists() else ''
report['action'] = action


def read_pixels(rt):
    """Bulk raw readback of the whole RT. Returns (size_x, size_y, flat LinearColor list) or None."""
    world = editor.get_game_world()
    size_x = rt.get_editor_property('size_x')
    size_y = rt.get_editor_property('size_y')
    attempts = (
        ('raw_pixel_area', lambda: unreal.RenderingLibrary.read_render_target_raw_pixel_area(world, rt, 0, 0, size_x, size_y)),
        ('raw', lambda: unreal.RenderingLibrary.read_render_target_raw(world, rt, 0, 0, size_x, size_y, False)),
    )
    for name, call in attempts:
        try:
            values = call()
        except Exception as error:  # noqa: BLE001
            if len(report['read_errors']) < 5:
                report['read_errors'].append(f'{name}: {type(error).__name__}: {error}')
            continue
        if values:
            return size_x, size_y, list(values)
        if len(report['read_errors']) < 5:
            report['read_errors'].append(f'{name}: returned no values')
    return None


def sample(rt, label):
    size_x = rt.get_editor_property('size_x')
    size_y = rt.get_editor_property('size_y')
    info = {'label': label, 'name': rt.get_name(), 'size': f'{size_x}x{size_y}',
            'format': str(rt.get_editor_property('render_target_format'))}
    pixels = read_pixels(rt)
    if pixels is None:
        info['read'] = 'failed'
        return info
    size_x, size_y, flat = pixels
    info['pixels_returned'] = len(flat)
    stride = max(1, size_x // STRIDE_TARGET)
    samples = []
    for y in range(0, size_y, stride):
        row = y * size_x
        for x in range(0, size_x, stride):
            index = row + x
            if index >= len(flat):
                break
            value = flat[index]
            samples.append((x, y, value.r, value.g, value.b))
    if not samples:
        info['read'] = 'no samples'
        return info
    info['sample_count'] = len(samples)
    magnitudes = sorted((r * r + g * g) ** 0.5 for _, _, r, g, _ in samples)
    densities = sorted(abs(b) for _, _, _, _, b in samples)
    info['velo_max'] = round(magnitudes[-1], 5)
    info['velo_p90'] = round(magnitudes[int(len(magnitudes) * 0.9)], 5)
    info['velo_mean'] = round(sum(magnitudes) / len(magnitudes), 5)
    info['velo_min'] = round(magnitudes[0], 5)
    info['velo_nonzero_samples'] = sum(1 for m in magnitudes if m > 1e-4)
    info['density_max'] = round(densities[-1], 5)
    info['density_mean'] = round(sum(densities) / len(densities), 5)
    a_values = [abs(v.a) for v in flat]
    info['alpha_mean'] = round(sum(a_values) / len(a_values), 5)
    info['alpha_max'] = round(max(a_values), 5)
    # Per-axis breakdown: a signed mean reveals a directional bias (a uniform push);
    # a near-zero signed mean with large |component| means the axis alternates.
    for axis, values in (('r', [s[2] for s in samples]), ('g', [s[3] for s in samples])):
        info[f'{axis}_mean_signed'] = round(sum(values) / len(values), 5)
        info[f'{axis}_min'] = round(min(values), 5)
        info[f'{axis}_max'] = round(max(values), 5)
        info[f'{axis}_abs_mean'] = round(sum(abs(v) for v in values) / len(values), 5)
        info[f'{axis}_pos_frac'] = round(sum(1 for v in values if v > 1e-4) / len(values), 3)
        info[f'{axis}_neg_frac'] = round(sum(1 for v in values if v < -1e-4) / len(values), 3)
    info['top_samples'] = [{'x': x, 'y': y, 'R': round(r, 4), 'G': round(g, 4),
                            'velo': round((r * r + g * g) ** 0.5, 4), 'density': round(b, 4)}
                           for x, y, r, g, b in sorted(samples, key=lambda s: -(s[2] ** 2 + s[3] ** 2))[:5]]

    # Compact spatial maps: a smooth ramp = position/UV-like data, blobs co-located with density = velocity-like.
    def map_of(pick, scale):
        lines = []
        step = max(1, size_y // 16)
        step_x = max(1, size_x // 16)
        for y in range(0, size_y, step):
            row = y * size_x
            chars = []
            for x in range(0, size_x, step_x):
                index = row + x
                value = pick(flat[index]) if index < len(flat) else 0.0
                bucket = int(max(0.0, min(0.99, abs(value) / scale)) * 10)
                chars.append(str(bucket) if bucket < 10 else '9')
            lines.append(''.join(chars))
        return lines

    info['map_density_0to1'] = map_of(lambda v: v.b, 1.0)
    info['map_absR_0to1'] = map_of(lambda v: v.r, 1.0)
    info['map_absG_0to1'] = map_of(lambda v: v.g, 1.0)
    return info


if not level_editor.is_in_play_in_editor():
    report['note'] = 'not in PIE'
else:
    world = editor.get_game_world()
    report['in_pie'] = world is not None
    if world:
        seen = set()
        candidates = []
        for actor in unreal.GameplayStatics.get_all_actors_of_class(world, unreal.Actor):
            try:
                component = actor.get_component_by_class(unreal.FluidNinjaCppComponent)
            except Exception:  # noqa: BLE001
                component = None
            if component and component.get_name() not in seen:
                seen.add(component.get_name())
                candidates.append((actor, component))

        report['component_count'] = len(candidates)
        for actor, component in candidates:
            entry = {
                'actor': actor.get_name(),
                'component': component.get_name(),
                'use_rt_input': component.get_editor_property('UseRenderTargetAsInput'),
                'velo_offset_x': component.get_editor_property('VeloOffsetX'),
                'velo_offset_y': component.get_editor_property('VeloOffsetY'),
                'velo_strength': component.get_editor_property('VeloStrength'),
                'output_material_selected': component.get_editor_property('OutputMaterialSelected'),
                'loaded_preset': component.get_editor_property('LoadedPresetAsset').get_name()
                if component.get_editor_property('LoadedPresetAsset') else None,
            }
            capture = component.get_editor_property('InputRenderTarget')
            entry['capture_rt'] = capture.get_name() if capture else None
            if capture and action == 'clear':
                try:
                    unreal.RenderingLibrary.clear_render_target2d(world, capture, unreal.LinearColor(0.0, 0.0, 0.0, 0.0))
                    entry['cleared'] = True
                except Exception as error:  # noqa: BLE001
                    entry['cleared'] = f'failed: {type(error).__name__}: {error}'
            if capture:
                entry['capture'] = sample(capture, 'niagara capture (RG=velocity, B=density)')
            sim_rt = component.get_velocity_render_target()
            if sim_rt:
                entry['sim'] = sample(sim_rt, 'fluid sim packed buffer (RG=velocity, B=density)')
            if 'capture' in entry and 'sim' in entry:
                cap = entry['capture'].get('velo_max')
                sim = entry['sim'].get('velo_max')
                if isinstance(cap, float) and isinstance(sim, float) and sim > 1e-6:
                    entry['velo_max_ratio_capture_over_sim'] = round(cap / sim, 3)
            report['components'].append(entry)

out = Path(unreal.Paths.project_saved_dir(), 'FluidNinjaVelocityProbe.json')
out.write_text(json.dumps(report, indent=2), encoding='utf-8')
print(json.dumps(report, indent=2, ensure_ascii=False))
