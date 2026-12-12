"""Summarize paired query captures; reject missing frames and phase mismatch."""
import argparse, csv, hashlib, json, math, statistics as st, struct
from pathlib import Path

p = argparse.ArgumentParser()
p.add_argument('root', type=Path)
a = p.parse_args()
root = a.root
jobs = json.loads((root/'jobs.json').read_text(encoding='utf-8'))
manifest = json.loads((root/'manifest.json').read_text(encoding='utf-8'))

def percentile(v, q):
    v = sorted(v); i = (len(v)-1)*q; lo = int(i)
    return v[lo] + (v[min(lo+1,len(v)-1)]-v[lo])*(i-lo)

def config(path):
    return dict(line.split('=',1) for line in path.read_text(encoding='utf-8-sig').splitlines() if '=' in line)

records = []
for j in jobs:
    folder = root/j['id']
    assert (folder/'complete.txt').exists(), f'Missing completion: {folder}'
    rows=[]
    for row in csv.DictReader((folder/'frames.csv').open(encoding='utf-8-sig',newline='')):
        try: frame=float(row.get('FrameTime',''))
        except (ValueError,TypeError): continue
        if math.isfinite(frame) and frame>0: rows.append(row)
    assert len(rows)==manifest['samples'], (j['id'],len(rows))
    metrics={}
    for key in rows[0]:
        if not key or not (key.startswith('FluidNinja') or key in ('FrameTime','GameThreadTime','RenderThreadTime','RHIThreadTime','GPUTime','RDGCount/Passes','RHI/DrawCalls')): continue
        vals=[float(r[key]) for r in rows[5:-5]]
        assert all(math.isfinite(v) for v in vals), key
        metrics[key]=dict(mean=st.mean(vals),p95=percentile(vals,.95),p99=percentile(vals,.99))
    begin=config(folder/'effective-config.txt'); end=config(folder/'end-config.txt')
    assert int(begin['TotalWorldFrames'])==manifest['warmup'], j['id']
    assert int(end['TotalWorldFrames'])==manifest['warmup']+manifest['samples']+2, j['id']
    records.append(dict(**j,metrics=metrics,config=begin,end_config=end,
        buffers={f.name:hashlib.sha256(f.read_bytes()).hexdigest() for f in folder.glob('*.rgba16f')},
        trace_bytes=(folder/'capture.utrace').stat().st_size if j['trace'] else None))

pairs=[]
input_keys=['PositionArray','LastPositionArray','VelocityArray','BrushSizeArray']
for old in records:
    if old['version']!='Native' or old['mode']!=0: continue
    new=next(r for r in records if r['condition']==old['condition'] and r['repeat']==old['repeat'] and r['mode']==1)
    changes={k:dict(old=v['mean'],new=new['metrics'][k]['mean'],saved_ms=v['mean']-new['metrics'][k]['mean'],
        saved_percent=(1-new['metrics'][k]['mean']/v['mean'])*100 if v['mean'] else None)
        for k,v in old['metrics'].items() if k in new['metrics']}
    buffers={name: old['buffers'][name]==new['buffers'].get(name) for name in old['buffers']}
    assert buffers and all(buffers.values()), f'Output buffer mismatch: {old["id"]} vs {new["id"]}: {buffers}'
    inputs={k: old['end_config'].get(k)==new['end_config'].get(k) for k in input_keys}
    assert all(inputs.values()), f'Input/history mismatch: {old["id"]}'
    pairs.append(dict(condition=old['condition'],repeat=old['repeat'],metrics=changes,buffer_equal=buffers,input_equal=inputs))

groups=[]
for condition in dict.fromkeys(p['condition'] for p in pairs):
    ps=[p for p in pairs if p['condition']==condition]
    metrics={}
    for key in ps[0]['metrics']:
        values=[p['metrics'][key] for p in ps]
        metrics[key]=dict(old=st.median(v['old'] for v in values),new=st.median(v['new'] for v in values),
            paired_saved_percent=st.median(v['saved_percent'] for v in values) if all(v['saved_percent'] is not None for v in values) else None,
            all_three_improved=all(v['new']<v['old'] for v in values),
            repeats=values)
        for mode,label in ((0,'old'),(1,'new')):
            runs=[r for r in records if r['condition']==condition and r['mode']==mode]
            for q in ('p95','p99'): metrics[key][label+'_'+q]=st.median(r['metrics'][key][q] for r in runs if key in r['metrics'])
    groups.append(dict(condition=condition,metrics=metrics))

result=dict(manifest=manifest,records=records,pairs=pairs,groups=groups,
    notes=['Every run trims first/last five CSV frames. Aggregate is median of three run means; paired percent is median of paired relative changes.',
           'Nested CPU timings overlap and must not be summed. Fixed simulation dt is not a wall-clock FPS cap.',
           'Baseline is native query mode 0 in same instrumented DLL, not the old BP implementation. BP2 is a separate diagnostic.',
           'World32/Surface32 inject 32 deterministic points plus authored input, with 1000 filler actors including 16 non-ticking fluid owners; not a real bone-animation benchmark.'])
(root/'summary.json').write_text(json.dumps(result,indent=2,ensure_ascii=False),encoding='utf-8')
for g in groups:
    print(g['condition'])
    for key in ('FrameTime','GameThreadTime','GPUTime','FluidNinjaOptimization/GameThread/InjectTrackedWorldPointMs','FluidNinjaOptimization/WorldScans','FluidNinjaOptimization/ActorsVisited','RDGCount/Passes'):
        m=g['metrics'].get(key)
        if m: print(f'  {key}: {m["old"]:.6f} -> {m["new"]:.6f}; paired saving {m["paired_saved_percent"]}; consistent={m["all_three_improved"]}')
print(f'All {len(pairs)} native pairs have byte-identical RT_Composite/RT_Painter and identical input/history arrays.')
