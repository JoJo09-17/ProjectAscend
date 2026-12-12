"""Encode the DevelopmentMap PIE capture with its actual game-time intervals."""
from pathlib import Path
import json
from PIL import Image
report=json.loads(Path('Saved/ArcherDummyPIE.json').read_text(encoding='utf8'))
assert report['status']=='passed'
root=Path(report['frames'])
for slot,skill in enumerate(('FireThread','Kindling'),1):
    times=[t for t,hp in json.loads((root/f'{slot}.json').read_text())]
    paths=sorted(root.glob(f'{slot}_*.png'))
    assert len(paths)==len(times)
    # Skip viewport-only fallback frames so HUD bars never flash off.
    kept=[]
    for t,path in zip(times,paths):
        with Image.open(path) as im:
            if im.size==(2578,1398): kept.append((t,path))
    assert len(kept)>.9*len(paths)
    times,paths=zip(*kept)
    frames=[]
    for path in paths:
        with Image.open(path) as im:
            # This editor layout has the PIE viewport in the top left pane.
            rect=(520,190,1420,990)
            frame=im.crop(rect).convert('RGB').resize((630,560),Image.Resampling.LANCZOS)
            frames.append(frame.quantize(256,method=Image.Quantize.FASTOCTREE,dither=Image.Dither.NONE))
    durations=[max(20,10*(round(b*100)-round(a*100))) for a,b in zip(times,times[1:])]+[400]
    out=Path(f'Docs/Media/DevelopmentMap/DA_Archer_{skill}.gif')
    frames[0].save(out,save_all=True,append_images=frames[1:],loop=0,duration=durations,optimize=False)
    with Image.open(out) as im:
        print(skill,im.n_frames,out.stat().st_size)
        assert im.n_frames>=len(times)*.9
        im.seek(len(times)-1)
        im.load()
