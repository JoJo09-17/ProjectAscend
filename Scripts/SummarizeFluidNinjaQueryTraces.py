"""Validate trace regions and separate GPU queues from thread-filtered exports."""
import argparse, csv, json, re
from pathlib import Path
p=argparse.ArgumentParser(); p.add_argument('root',type=Path); a=p.parse_args()
root=a.root; jobs=json.loads((root/'jobs.json').read_text(encoding='utf-8')); result=[]
def read(path):
    data={}
    for r in csv.DictReader(path.open(encoding='utf-8-sig')):
        v=data.setdefault(r['Name'],dict(count=0,inclusive_seconds=0.,exclusive_seconds=0.))
        for k,f in [('count','Count'),('inclusive_seconds','Incl'),('exclusive_seconds','Excl')]: v[k]+=float(r[f])
    return data
for j in jobs:
    if j['repeat']!=1 or not j['trace']: continue
    folder=root/j['id']; gpu=read(folder/'timers-GPU.csv'); record=dict(id=j['id'],threads={})
    for label in ('GameThread','RenderThread','RHIThread','GPU'):
        data=read(folder/f'timers-{label}.csv')
        # UE 5.7 exporter includes GPU queues even when -threads selects a CPU
        # thread. Subtract GPU-only aggregates, never sum mixed inclusive rows.
        if label!='GPU':
            for name,v in data.items():
                for key in v: v[key]=max(0,v[key]-gpu.get(name,{}).get(key,0))
        data={k:v for k,v in data.items() if v['count']>0}
        log=(folder/f'Insights-{label}.log').read_text(encoding='utf-8-sig',errors='replace')
        assert re.search(r'Detected 1 regions',log), f'Missing steady region {j["id"]}/{label}'
        record['threads'][label]=dict(top_exclusive=sorted([dict(name=k,**v) for k,v in data.items()],key=lambda x:x['exclusive_seconds'],reverse=True)[:12],
            fluid={k:v for k,v in data.items() if k.startswith('FluidNinja_')},
            gpu_order_warnings=[l for l in log.splitlines() if '[GpuProfiler] Number of' in l],
            memory_warning=bool(re.search(r'TagTracker errors',log)))
    result.append(record)
(root/'trace-summary.json').write_text(json.dumps(result,indent=2),encoding='utf-8')
for record in result:
    print(record['id'])
    for name,v in record['threads']['GameThread']['fluid'].items():
        if name in ('FluidNinja_WorldActorScan','FluidNinja_CollisionQuery'): print(name,v)
    if record['id']=='Example2-M1-R1':
        print('Render thread top exclusive',record['threads']['RenderThread']['top_exclusive'][:6])
print('Validated',len(result),'trace captures /',len(result)*4,'thread exports')
