"""Export and attribute MeasureSlimeGPU traces without launching an editor.

Preparation only (writes export response files/manifest):
  python Scripts/AnalyzeSlimeGPUTraces.py plan
When the six traces are complete, explicitly run:
  python Scripts/AnalyzeSlimeGPUTraces.py all
Or run `export` and `analyze` separately. `--self-test` uses synthetic intervals
only and never starts Insights. `--comparison` selects a preserved benchmark JSON.

Actual timing EVENTS are filtered by thread metadata and row ThreadId/ThreadName.
ExportTimerStatistics is deliberately not used. Nested selected scopes are
interval-unioned per frame; inclusive per-timer values must never be added.
"""
import argparse
import bisect
import collections
import csv
import heapq
import json
import math
import re
import subprocess
import sys
from dataclasses import dataclass
from pathlib import Path


PROJECT = Path(__file__).resolve().parents[1]
ENGINE = PROJECT.parent / 'UnrealEngine'
COLUMNS = 'ThreadId,ThreadName,TimerId,TimerName,StartTime,EndTime,Duration,Depth'


@dataclass(frozen=True)
class Event:
    thread: int
    timer: int
    name: str
    start: float
    end: float
    duration: float
    depth: int


def rows(path):
    with path.open(encoding='utf-8-sig', newline='') as stream:
        yield from csv.DictReader(stream)


def stats(values):
    ordered = sorted(values)
    if not ordered:
        return {'frames': 0, 'mean_ms': None, 'p50_ms': None, 'p95_ms': None, 'p99_ms': None, 'max_ms': None, 'sum_ms': 0.}

    def percentile(fraction):
        position = (len(ordered) - 1) * fraction
        lower = math.floor(position)
        upper = math.ceil(position)
        return ordered[lower] + (ordered[upper] - ordered[lower]) * (position - lower)

    return {'frames': len(ordered), 'mean_ms': sum(ordered) / len(ordered),
            'p50_ms': percentile(.5), 'p95_ms': percentile(.95), 'p99_ms': percentile(.99),
            'max_ms': ordered[-1], 'sum_ms': sum(ordered)}


def union_seconds(intervals):
    ordered = sorted((a, b) for a, b in intervals if b > a)
    total = 0.
    if not ordered:
        return total
    start, end = ordered[0]
    for a, b in ordered[1:]:
        if a <= end:
            end = max(end, b)
        else:
            total += end - start
            start, end = a, b
    return total + end - start


def selected_attribution(intervals):
    """Partition the UNION among deepest selected scopes; not UE exclusive time.

    Non-Slime children are not exported, so their time remains in the selected
    Slime ancestor. This partition is additive only within one thread/queue.
    """
    changes = []
    for index, (a, b, name, depth) in enumerate(intervals):
        if b > a:
            changes.append((a, 1, index, name, depth, b - a))
            changes.append((b, -1, index, name, depth, b - a))
    changes.sort()
    alive, heap, result = set(), [], collections.defaultdict(float)
    previous = changes[0][0] if changes else 0.
    for moment, kind, index, name, depth, duration in changes:
        while heap and heap[0][2] not in alive:
            heapq.heappop(heap)
        if heap and moment > previous:
            result[heap[0][3]] += moment - previous
        if kind == 1:
            alive.add(index)
            heapq.heappush(heap, (-depth, duration, index, name))
        else:
            alive.discard(index)
        previous = moment
    return dict(result)


def full_frames(events, region):
    candidates = sorted((event for event in events if event.name == 'Frame'
                         and event.start >= region[0] + .000001
                         and event.end <= region[1] - .000001), key=lambda event: (event.start, -event.end))
    # Prefer outer Frame scopes if a provider emits more than one level.
    frames = []
    for event in candidates:
        if frames and event.start >= frames[-1].start and event.end <= frames[-1].end:
            continue
        frames.append(event)
    return frames


def per_frame(frames, events, attribution=True):
    starts = [frame.start for frame in frames]
    ends = [min(frame.end, starts[index + 1]) if index + 1 < len(frames) else frame.end
            for index, frame in enumerate(frames)]
    buckets = [[] for _ in frames]
    selected = [event for event in events if 'slime' in event.name.lower()]
    for event in selected:
        index = bisect.bisect_right(ends, event.start)
        while index < len(frames) and starts[index] < event.end:
            a, b = max(event.start, starts[index]), min(event.end, ends[index])
            if b > a:
                buckets[index].append((a, b, event.name, event.depth))
            index += 1
    names = sorted({event.name for event in selected})
    categories = {
        'all_slime_union_ms': lambda name: True,
        'cpu_simulation_union_ms': lambda name: name == 'SlimeSimulation',
        'gpu_gameplay_union_ms': lambda name: name == 'SlimeGPU_Gameplay',
        'surface_union_ms': lambda name: name in ('SlimeSurface', 'SlimeGPUSurface')
            or name.startswith(('Slime.Surface.', 'SlimeGPU.Surface.')),
        'hit_union_ms': lambda name: name == 'MulticastSlimeHit',
        'gpu_solver_union_ms': lambda name: name.startswith('SlimeGPU.Solver'),
        'gpu_reconstruction_union_ms': lambda name: name.startswith('SlimeGPU.')
            and not name.startswith(('SlimeGPU.Solver', 'SlimeGPU.Surface.')),
    }
    result = []
    inclusive = {name: [] for name in names}
    partition = {name: [] for name in names}
    for index, (frame, intervals) in enumerate(zip(frames, buckets)):
        row = {'frame_index': index, 'start_s': frame.start, 'end_s': ends[index],
               'frame_ms': frame.duration * 1000., 'window_ms': (ends[index] - frame.start) * 1000.,
               'selected_scope_intersections': len(intervals)}
        for name, predicate in categories.items():
            row[name] = union_seconds((a, b) for a, b, timer, depth in intervals if predicate(timer)) * 1000.
        attributed = selected_attribution(intervals) if attribution else {}
        for name in names:
            inclusive[name].append(union_seconds((a, b) for a, b, timer, depth in intervals if timer == name) * 1000.)
            if attribution:
                partition[name].append(attributed.get(name, 0.) * 1000.)
        if attribution:
            assert abs(sum(attributed.values()) * 1000. - row['all_slime_union_ms']) < .00001
        assert row['all_slime_union_ms'] <= row['window_ms'] + .00001
        result.append(row)
    output = {'frame_count': len(frames), 'scope_event_count': len(selected),
              'per_frame': result, 'frame_ms': stats([row['frame_ms'] for row in result]),
              'categories': {name: stats([row[name] for row in result]) for name in categories},
              'per_timer_inclusive_union': {name: stats(values) for name, values in inclusive.items()},
              'raw_call_counts': dict(collections.Counter(event.name for event in selected)),
              'selected_scope_attribution': {name: stats(values) for name, values in partition.items()} if attribution else None,
              'top_slime_frames': sorted(result, key=lambda row: row['all_slime_union_ms'], reverse=True)[:10]}
    return output


def checked_path(path):
    value = Path(path).resolve().as_posix()
    assert '"' not in value and '\n' not in value and '\r' not in value
    return value


def prepare(comparison_path, output_root=None, allow_incomplete=False):
    comparison = json.loads(comparison_path.read_text(encoding='utf-8-sig'))
    expected = {'cpu_1', 'cpu_2', 'cpu_4', 'gpu_1', 'gpu_2', 'gpu_4'}
    cases = [case for case in comparison.get('cases', []) if case.get('trace_file')]
    if not allow_incomplete:
        assert comparison.get('status') == 'passed', 'Benchmark must finish successfully before trusted A/B attribution.'
        assert {case['name'] for case in cases} == expected
        assert all(case.get('passed') for case in cases)
    assert cases, 'No trace-bearing benchmark cases.'
    root = output_root or Path(comparison['trace']['directory']) / 'Attribution'
    root = root.resolve()
    root.mkdir(parents=True, exist_ok=True)
    jobs = []
    for case in cases:
        assert re.fullmatch(r'(cpu|gpu)_[124]', case['name']), case['name']
        region = case.get('trace_region', 'SlimeAB_' + case['name'])
        assert re.fullmatch(r'SlimeAB_(cpu|gpu)_[124]', region), region
        folder = root / case['name']
        folder.mkdir(exist_ok=True)
        trace_path = Path(case['trace_file']).resolve()
        events = folder / ('events-' + region + '.csv')
        commands = [
            'TimingInsights.ExportThreads "%s"' % checked_path(folder / 'threads.csv'),
            'TimingInsights.ExportTimers "%s"' % checked_path(folder / 'timers.csv'),
            'TimingInsights.ExportTimingEvents "%s" -columns=%s -timers=Frame,*Slime*,*slime* -region=%s'
            % (checked_path(folder / 'events-{region}.csv'), COLUMNS, region),
        ]
        response = folder / 'export.rsp'
        response.write_text('\n'.join(commands) + '\n', encoding='utf-8')
        jobs.append({'name': case['name'], 'use_gpu': case['use_gpu'], 'actor_count': case['actor_count'],
                     'trace': str(trace_path), 'region': region, 'folder': str(folder), 'response': str(response),
                     'events': str(events), 'log': str(folder / 'InsightsExport.log'),
                     'backend_before': case.get('backend_before'), 'backend_after': case.get('backend_after'),
                     'whole_frame_ms_from_benchmark': case.get('whole_frame_ms')})
    manifest = {'comparison': str(comparison_path), 'root': str(root), 'jobs': jobs,
                'exporter_contract': 'UE TimingProfilerManager.cpp: ExportThreads, ExportTimers, ExportTimingEvents -timers= -region=; InsightsManager.cpp @= response file; UserInterfaceCommand.cpp -NoUI -AutoQuit -ExecOnAnalysisCompleteCmd.',
                'no_ExportTimerStatistics_used': True}
    (root / 'manifest.json').write_text(json.dumps(manifest, indent=2), encoding='utf-8')
    return manifest


def export(manifest, executable, timeout, force=False):
    assert executable.is_file(), executable
    for job in manifest['jobs']:
        folder, events = Path(job['folder']), Path(job['events'])
        required = [events, folder / 'threads.csv', folder / 'timers.csv', Path(job['log'])]
        if not force and all(path.is_file() for path in required):
            print('Reuse exports:', job['name'], flush=True)
            continue
        trace_path = Path(job['trace'])
        assert trace_path.is_file() and trace_path.stat().st_size > 256, trace_path
        # UE requires quotes around a key's value. This is a Windows command line
        # passed directly to CreateProcess (shell=False), not a shell command.
        command = ('"%s" -OpenTraceFile="%s" -AutoQuit -NoUI '
                   '-ExecOnAnalysisCompleteCmd="@=%s" -ABSLOG="%s"') % (
                       checked_path(executable), checked_path(trace_path),
                       checked_path(job['response']), checked_path(job['log']))
        print('Exporting:', job['name'], flush=True)
        process = subprocess.Popen(command, shell=False, creationflags=getattr(subprocess, 'CREATE_NO_WINDOW', 0),
                                   stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        try:
            code = process.wait(timeout=timeout)
        except subprocess.TimeoutExpired:
            process.terminate()  # Only the new headless Insights export process.
            process.wait(timeout=30)
            raise RuntimeError('Insights export timed out: ' + job['name'])
        assert code == 0 and all(path.is_file() for path in required), 'Export failed: ' + job['log']


def analyze_case(job):
    folder = Path(job['folder'])
    threads = {int(row['Id']): row for row in rows(folder / 'threads.csv')}
    timers = {int(row['Id']): row for row in rows(folder / 'timers.csv')}
    game_ids = {key for key, value in threads.items() if value['Name'] == 'GameThread'}
    assert len(game_ids) == 1, 'Ambiguous or missing GameThread metadata: ' + repr(game_ids)
    log = Path(job['log']).read_text(encoding='utf-8-sig', errors='replace')
    matches = re.findall(r"region '" + re.escape(job['region']) + r"' \[([\d.eE+-]+) \.\. ([\d.eE+-]+)\]", log)
    assert len(matches) == 1, 'Need exactly one measured region in ' + job['log']
    region = [float(value) for value in matches[0]]
    assert region[1] > region[0]
    by_thread = collections.defaultdict(list)
    seen, row_counts, mismatches = set(), collections.Counter(), []
    for row in rows(Path(job['events'])):
        tid, timer = int(row['ThreadId']), int(row['TimerId'])
        metadata = threads.get(tid)
        assert metadata, 'Event references an unlisted thread: ' + repr(row)
        if row['ThreadName'] != metadata['Name']:
            mismatches.append({'id': tid, 'row_name': row['ThreadName'], 'metadata_name': metadata['Name']})
            continue
        row_counts[(tid, row['ThreadName'])] += 1
        duration = float(row['Duration'])
        if duration <= 0.:
            continue
        start = float(row['StartTime'])
        event = Event(tid, timer, row['TimerName'], start, start + duration, duration, int(row['Depth']))
        if event in seen:
            continue
        seen.add(event)
        assert timer in timers and timers[timer]['Name'] == event.name, 'Event/timer metadata disagrees.'
        if tid in game_ids:
            assert timers[timer]['Type'] == 'CPU', 'GPU timer leaked into actual GameThread events.'
        by_thread[tid].append(event)
    assert not mismatches, 'Thread metadata/name mismatches: ' + repr(mismatches[:8])
    game_id = next(iter(game_ids))
    game_frames = full_frames(by_thread[game_id], region)
    assert len(game_frames) >= 120, 'Fewer than 120 complete measured GameThread frames.'
    game = per_frame(game_frames, by_thread[game_id])
    expected_scope = 'SlimeGPU_Gameplay' if job['use_gpu'] else 'SlimeSimulation'
    assert game['raw_call_counts'].get(expected_scope, 0) > 0, 'Expected backend scope missing: ' + expected_scope
    gpu_ids = [tid for tid in by_thread if threads[tid].get('Group') == 'GPU' or threads[tid]['Name'].startswith('GPU')]
    # Modern queue timelines and old GPU1/GPU2 aliases can coexist. Prefer actual
    # GPUx-Queue timelines so the same physical events are not reported twice.
    queue_ids = [tid for tid in gpu_ids if re.match(r'^GPU\d+-', threads[tid]['Name'])]
    selected_gpu_ids = queue_ids or gpu_ids
    graphics_ids = [tid for tid in selected_gpu_ids if 'Graphics' in threads[tid]['Name']]
    reference_id = next((tid for tid in graphics_ids + selected_gpu_ids if full_frames(by_thread[tid], region)), None)
    gpu_frames = full_frames(by_thread[reference_id], region) if reference_id is not None else game_frames
    gpu_reference = threads[reference_id]['Name'] if reference_id is not None else 'GameThread time windows (no GPU Frame events)'
    gpu = {'reference_frames': gpu_reference, 'queues': {}, 'excluded_legacy_aliases': [threads[tid]['Name'] for tid in gpu_ids if tid not in selected_gpu_ids]}
    combined = []
    for tid in selected_gpu_ids:
        gpu_events = by_thread[tid]
        assert all(timers[event.timer]['Type'] == 'GPU' for event in gpu_events), 'CPU event found in a GPU queue.'
        gpu['queues'][threads[tid]['Name']] = {'thread_id': tid, **per_frame(gpu_frames, gpu_events)}
        combined.extend(gpu_events)
    gpu['any_queue_activity_union'] = per_frame(gpu_frames, combined, attribution=False)
    other_cpu = {}
    for tid, events in by_thread.items():
        if tid == game_id or tid in gpu_ids or not any('slime' in event.name.lower() for event in events):
            continue
        other_cpu[threads[tid]['Name'] + ':' + str(tid)] = {'thread_id': tid, **per_frame(game_frames, events)}
    warnings = []
    if job['use_gpu'] and not any('slime' in event.name.lower() for event in combined):
        warnings.append('No Slime-named GPU events were captured. Do not infer kernel cost from CPU/Slate frame deltas; enable GPU/RDG timing events and recapture.')
    return {'name': job['name'], 'actor_count': job['actor_count'], 'use_gpu': job['use_gpu'],
            'trace': job['trace'], 'region': job['region'], 'region_seconds': region,
            'thread_rows': [{'id': tid, 'name': name, 'rows': count} for (tid, name), count in row_counts.items()],
            'actual_game_thread_id': game_id, 'game_thread': game, 'gpu': gpu, 'other_cpu_threads': other_cpu,
            'backend_before': job.get('backend_before'), 'backend_after': job.get('backend_after'),
            'whole_frame_ms_from_benchmark': job.get('whole_frame_ms_from_benchmark'), 'warnings': warnings}


def analyze(manifest):
    results = []
    for job in manifest['jobs']:
        result = analyze_case(job)
        detail = Path(job['folder']) / 'attribution.json'
        detail.write_text(json.dumps(result, indent=2), encoding='utf-8')
        compact = {'name': result['name'], 'actor_count': result['actor_count'], 'detail': str(detail),
                   'region_seconds': result['region_seconds'], 'actual_game_thread_id': result['actual_game_thread_id'],
                   'game_thread_frame_ms': result['game_thread']['frame_ms'],
                   'game_thread_slime_categories': result['game_thread']['categories'],
                   'game_thread_scope_partition': result['game_thread']['selected_scope_attribution'],
                   'gpu_frame_reference': result['gpu']['reference_frames'],
                   'gpu_slime_any_queue_union_ms': result['gpu']['any_queue_activity_union']['categories']['all_slime_union_ms'],
                   'gpu_queues': {name: data['categories'] for name, data in result['gpu']['queues'].items()},
                   'warnings': result['warnings']}
        results.append(compact)
        print(json.dumps(compact, ensure_ascii=False), flush=True)
    output = Path(manifest['root']) / 'SlimeGPUTraceComparison.json'
    report = {'comparison': manifest['comparison'], 'cases': results,
              'method': {'actual_event_filter': 'ThreadId resolves through threads.csv AND ThreadName matches. GameThread ID is discovered, never assumed to be 2. GPU queues are separately typed and never included in GameThread.',
                         'window': 'Exactly the named SlimeAB_* trace region; first/last partial Frame scopes excluded. Zero-duration trace-tail frames excluded.',
                         'precision': 'Use Duration seconds for each span (end = exported StartTime + precise Duration); endpoints may inherit the exporter 9-significant-digit StartTime precision. Adjacent frame windows are clipped to avoid boundary double-counting.',
                         'no_nested_double_count': 'all_slime_union_ms merges overlapping intervals. Per-timer inclusive unions are NOT additive. selected_scope_attribution partitions the union among deepest selected Slime scopes; it includes their non-Slime children and is not Insights exclusive time.',
                         'gpu': 'Each real GPU queue is reported separately against one graphics-frame timeline. any_queue_activity_union is a wall-time union across queues, not summed parallel GPU work or marginal frame cost. Legacy GPU1/2 aliases are excluded when modern queue tracks exist.',
                         'cpu_threads': 'GameThread inclusive elapsed includes worker waits. Other CPU threads are separately reported in GameThread time windows; do not add them as wall-frame cost.',
                         'missing_gpu_events': 'Missing Slime GPU event names produces an explicit warning, never a claimed zero-cost GPU solver.',
                         'percentiles': 'Linear interpolation at (N-1)*q over all complete frames, including zero-work frames.'}}
    output.write_text(json.dumps(report, indent=2), encoding='utf-8')
    print('Wrote', output)


def self_test():
    assert union_seconds([(0, 2), (1, 3), (4, 5)]) == 4
    assert selected_attribution([(0, 4, 'outer', 0), (1, 3, 'inner', 1)]) == {'outer': 2., 'inner': 2.}
    frames = [Event(2, 0, 'Frame', 0, 1, 1, 0), Event(2, 0, 'Frame', 1, 2, 1, 0)]
    events = [Event(2, 1, 'SlimeSimulation', .2, 1.2, 1., 2),
              Event(2, 2, 'SlimeSurface', .4, .6, .2, 3)]
    result = per_frame(frames, events)
    assert math.isclose(result['per_frame'][0]['all_slime_union_ms'], 800.)
    assert math.isclose(result['per_frame'][1]['all_slime_union_ms'], 200.)
    assert math.isclose(result['selected_scope_attribution']['SlimeSimulation']['sum_ms'], 800.)
    assert math.isclose(result['selected_scope_attribution']['SlimeSurface']['sum_ms'], 200.)
    print('Synthetic union, nested attribution, and cross-frame clipping checks passed. No Insights process launched.')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('action', nargs='?', choices=('plan', 'export', 'analyze', 'all'), default='plan')
    parser.add_argument('--comparison', type=Path, default=PROJECT / 'Saved/SlimeGPUComparison.json')
    parser.add_argument('--output', type=Path)
    parser.add_argument('--insights', type=Path, default=ENGINE / 'Engine/Binaries/Win64/UnrealInsights.exe')
    parser.add_argument('--timeout', type=float, default=180.)
    parser.add_argument('--force-export', action='store_true')
    parser.add_argument('--allow-incomplete', action='store_true')
    parser.add_argument('--self-test', action='store_true')
    args = parser.parse_args()
    if args.self_test:
        self_test()
        return
    manifest = prepare(args.comparison.resolve(), args.output, args.allow_incomplete)
    if args.action in ('export', 'all'):
        export(manifest, args.insights.resolve(), args.timeout, args.force_export)
    if args.action in ('analyze', 'all'):
        analyze(manifest)
    if args.action == 'plan':
        print('Prepared response files only:', manifest['root'])


if __name__ == '__main__':
    main()
