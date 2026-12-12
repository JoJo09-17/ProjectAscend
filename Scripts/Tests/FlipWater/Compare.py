"""Compare UE texture readback with deterministic frames from the original Codex fragment.

Run Compare.py path/to/flip-water.html --reference-only, run Capture.py inside the editor,
then run Compare.py path/to/flip-water.html. Requires Pillow, numpy and Google Chrome.
RGB and alpha are compared without resizing or tolerance. Scene pairs use the same fixed
UE camera with temporal effects and the filmic tone mapper disabled.
"""
import base64
import io
import json
import os
import re
import subprocess
import sys
import tempfile
from pathlib import Path
import numpy as np
from PIL import Image, ImageDraw, ImageOps

root=Path(__file__).resolve().parents[3]
folder=root/'Saved/FlipPixelParity'
folder.mkdir(parents=True,exist_ok=True)
original=Path(sys.argv[1]).read_text(encoding='utf8')
state=dict(rate=17,radius=.25,life=1,gravity=0,damping=2.76,flip=1,iterations=4,envRim=1,sheen=.7,
           spray=0,rim=1.6,azureLineWidth=2.5,azureLine=80,inkWidth=0,transparency=13,emission=0,
           azureBloom=75,azureBloomRadius=24,mintTransparency=0,mintEmission=0,mintBloom=42,mintBloomRadius=5)
driver="""
window.addEventListener('load',()=>{
const initial=Math.random;
Object.assign(config,PARAMS);
setColor('toon','shadow','#009dff');setColor('toon','highlight','#ffffff');setColor('toon','core','#ffffff');
const out=[];
for(const [label,mode] of [['MINT','mint'],['AZURE','toon'],['REALISTIC','real']]){
material.value=mode;
for(const frame of [1,16,30,66,80,...(mode==='real'?[]:[-2,-19,-34])]){
  held.checked=frame<0;beatPhase=0;heldBeats=0;
  let seed=1;Math.random=()=>{seed=(Math.imul(seed,1664525)+1013904223)>>>0;return seed/4294967296;};
  particles.length=0;hit=null;paused=false;previous=0;acc=0;pointer=1;
  const r=canvas.getBoundingClientRect();
  for(let i=0;i<Math.abs(frame);i++){
    if(i<18)trace({pointerId:1,clientX:r.left+(.30+i/180)*r.width,clientY:r.top+(.45+.08*Math.sin(i/8))*r.height,timeStamp:(i+1)*1000/60});
    else if(i===18){end();drawKeyPose();}
    tick((i+1)*1000/60+.00001);
  }
  out.push([label+(held.checked?'_HELD':'')+'_'+Math.abs(frame),canvas.toDataURL().split(',')[1]]);
}}
Math.random=initial;document.body.textContent='BEGINREFERENCE'+JSON.stringify(out)+'ENDREFERENCE';
});
""".replace('PARAMS',json.dumps(state))
# Disable autonomous animation; drive the original interaction/solver/draw path at exact times.
original=original.replace('requestAnimationFrame(tick);','').replace('})();',driver+'})();')
chrome=Path(os.environ['ProgramFiles'])/'Google/Chrome/Application/chrome.exe'
with tempfile.TemporaryDirectory() as tmp:
    page=Path(tmp)/'reference.html'
    page.write_text('<meta charset="utf-8">'+original,encoding='utf8')
    dom=subprocess.check_output([str(chrome),'--headless','--disable-gpu','--no-first-run','--user-data-dir='+tmp+'/profile',
                                '--dump-dom','--virtual-time-budget=1000',page.as_uri()],stderr=subprocess.DEVNULL).decode('utf8')
    captures=json.loads(re.search(r'BEGINREFERENCE(\[\[.*?\]\])ENDREFERENCE',dom,re.S)[1])
photo = re.search(r'background:center/cover url\(data:image/jpeg;base64,([^)]*)\)',original)[1]
backdrop = Image.open(io.BytesIO(base64.b64decode(photo))).convert('RGBA')
backdrop = ImageOps.fit(backdrop,(800,360))
sheet = Image.new('RGB',(1200,3*208),(28,32,38))
labels = ImageDraw.Draw(sheet)
for i, title in enumerate(('Codex', 'UE surface', 'Absolute RGBA difference x16')):
    labels.text((8+400*i,5),title,fill='white')
results=[]
for name,data in captures:
    path=folder/(name+'_reference.png')
    path.write_bytes(base64.b64decode(data))
    if '--reference-only' in sys.argv:continue
    actual=folder/(name+'.png')
    if not actual.exists():continue
    ref=np.asarray(Image.open(path).convert('RGBA')).astype(float)
    ue=np.asarray(Image.open(actual).convert('RGBA')).astype(float)
    if ue.shape != (360,800,4) or ref.shape != ue.shape:
        raise ValueError(f'{name}: unexpected image sizes {ue.shape} and {ref.shape}')
    err=np.abs(ue-ref)
    active=(ref[:,:,3]>0)|(ue[:,:,3]>0)
    vals=err[active] if active.any() else err
    if name.endswith('_30'):
        row = ['MINT','AZURE','REALISTIC'].index(name.split('_')[0])
        # Same background for both water layers; diff is computed on raw RGBA.
        for col, picture in enumerate((Image.alpha_composite(backdrop,Image.open(path).convert('RGBA')),
                                       Image.alpha_composite(backdrop,Image.open(actual).convert('RGBA')),
                                       Image.fromarray(np.uint8(np.clip(err.max(axis=2)*16,0,255))))):
            sheet.paste(picture.resize((400,180)),(400*col,26+208*row))
        labels.text((8,207+row*208),name,fill='white')
    results.append(dict(frame=name,different=int((err.max(axis=2)>0).sum()),active=int(active.sum()),max=int(err.max()),mae=round(float(vals.mean()),4),
                        exact=round(float((vals.max(axis=-1)==0).mean()),5),outside2=int((err.max(axis=2)>2).sum())))
if '--reference-only' in sys.argv:
    sys.exit(0)
scene_results=[]
scene_sheet=Image.new('RGB',(1200,624),(28,32,38))
scene_labels=ImageDraw.Draw(scene_sheet)
for i,title in enumerate(('Codex frame on UE mesh','Live FLIP on UE mesh','Absolute RGB difference x16')):
    scene_labels.text((8+400*i,5),title,fill='white')
for label in ('MINT','AZURE','REALISTIC'):
    a=folder/(label+'_16_scene.png')
    b=folder/(label+'_16_scene_reference.png')
    if a.exists() and b.exists():
        live=np.array(Image.open(a).convert('RGB'),dtype=int)
        control=np.array(Image.open(b).convert('RGB'),dtype=int)
        error=np.abs(live-control)
        row=len(scene_results)
        for col, image in enumerate((control, live, np.clip(error*16,0,255))):
            scene_sheet.paste(Image.fromarray(image.astype(np.uint8)).resize((400,180)),(col*400,26+208*row))
        scene_labels.text((8,207+row*208),label,fill='white')
        scene_results.append(dict(material=label,different=int(np.any(error,axis=-1).sum()),max=int(error.max()),
                                  visible=int((control.max(axis=2)>32).sum())))
scene_sheet.save(folder/'scene-comparison.png')
(folder/'scene-metrics.json').write_text(json.dumps(scene_results,indent=2))
print(json.dumps(scene_results,indent=2))
sheet.save(folder/'comparison.png')
print(json.dumps(results,indent=2))
(folder/'metrics.json').write_text(json.dumps(results,indent=2))
sys.exit(0 if len(results)==len(captures) and all(r['max']==0 for r in results) and len(scene_results)==3
            and all(r['visible'] and not r['different'] for r in scene_results) else 1)
