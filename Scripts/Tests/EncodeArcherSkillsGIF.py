"""Encode verified DevelopmentMap skill recordings. Pass one or more PIE report paths."""
import sys,json
from pathlib import Path
from PIL import Image
ids=dict(zip('flowing-fire-fan archer-blast-step archer-ember-vortex cinder-ground shattered-rain archer-wave-skip archer-rain-arrow archer-water-curtain archer-water-mirage'.split(),
             'Scroll_FlowingFireFan Archer_BlastStep ArcherPassive_EmberVortex Scroll_CinderGround Scroll_ShatteredRain Archer_WaveSkip Archer_RainArrow Archer_WaterCurtain Archer_WaterMirage'.split()))
dest=Path('Docs/Media/DevelopmentMap')
dest.mkdir(exist_ok=True)
for file in sys.argv[1:]:
    report=json.loads(Path(file).read_text(encoding='utf8'))
    root=Path(report['frames'])
    for c in report['cases']:
        key=c['name']
        if key not in ids: continue
        if key=='archer-water-mirage':
            if not(c['focused'] and c['slow']<c['speed']): continue
        elif key=='archer-water-curtain':
            if not(c['again'] and c['shift']>20):continue
        elif c['before'][0]<=c['after'][0]:continue
        paths=sorted(root.glob(key+'_*.png'))
        timeline=json.loads((root/(key+'.json')).read_text())
        assert len(paths)==len(timeline)
        frames=[]; times=[]
        for path,(t,hp) in zip(paths,timeline):
            with Image.open(path) as im:
                if im.size!=(2578,1398):continue
                frame=im.crop((480,185,1640,1055)).convert('RGB').resize((640,480),Image.Resampling.LANCZOS)
                frames.append(frame.quantize(256,method=Image.Quantize.FASTOCTREE,dither=Image.Dither.NONE))
                times.append(t)
        assert len(frames)>=len(paths)*.85
        durations=[max(20,10*(round(b*100)-round(a*100))) for a,b in zip(times,times[1:])]+[320]
        out=dest/('DA_'+ids[key]+'.gif')
        frames[0].save(out,save_all=True,append_images=frames[1:],duration=durations,loop=0,optimize=False)
        with Image.open(out) as im:
            assert im.n_frames>=len(frames)*.9
            im.seek(im.n_frames-1)
            im.load()
            print(key,im.n_frames,flush=True)
