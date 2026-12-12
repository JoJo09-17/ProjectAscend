"""Run RenderKuroStudies.cjs from the project root before encoding."""
from pathlib import Path
from concurrent.futures import ProcessPoolExecutor
from PIL import Image
import json,re

def encode(key):
    root=Path('Saved/KuroSkills',key)
    ticks=int((root/'done').read_text())
    frames=[]
    for j in range(0,ticks,4):
        with Image.open(root/f'{j}.png') as im:
            assert im.size==(640,336)
            frames.append(im.convert('RGB').quantize(256,method=Image.Quantize.FASTOCTREE,dither=Image.Dither.NONE))
    dest=Path('Docs/Media/KuroFluid',key+'.gif')
    dest.parent.mkdir(exist_ok=True)
    times=[round(j*100/60) for j in range(0,ticks,4)]+[round(ticks*100/60)]
    duration=[max(20,10*(b-a)) for a,b in zip(times,times[1:])]
    frames[0].save(dest,save_all=True,append_images=frames[1:],loop=0,duration=duration,optimize=True)
    with Image.open(dest) as gif:
        assert gif.n_frames>=12 and gif.info['loop']==0,key
        gif.seek(gif.n_frames-1)
        gif.load()
        return gif.n_frames

if __name__=='__main__':
    src=Path('Docs/KuroFluid-WaterFire.html').read_text(encoding='utf8')
    rows=json.loads(re.search(r'skills\.push\(\.\.\.(\[.*\])\);',src)[1])
    with ProcessPoolExecutor(5) as pool:
        frames=list(pool.map(encode,[r[0] for r in rows]))
    print(len(frames),sum(frames),min(frames))
