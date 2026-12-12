const {chromium}=require('playwright'),fs=require('fs'),path=require('path');
(async()=>{
const browser=await chromium.launch({channel:'chrome',headless:true,args:['--enable-unsafe-swiftshader','--disable-background-timer-throttling']});
try{
const p=await browser.newPage({viewport:{width:960,height:580}});
p.on('pageerror',e=>console.error(e.message));
await p.addInitScript(()=>{window.requestAnimationFrame=f=>window.tick=f});
const src=fs.readFileSync('Docs/KuroFluid-WaterFire.html','utf8').replace('let lastTime = performance.now();',`
window.grab=(i)=>{
 for(let j=0;j<4&&demo.frame<demo.end;j++)advanceDemo();
 updateStage();renderDisplay();
 const out=document.createElement('canvas');out.width=640;out.height=336;
 const g=out.getContext('2d');
 for(const el of [canvas,scene])g.drawImage(el,40,59,880,462,0,0,640,336);
 g.fillStyle='#d8e1eb';g.font='bold 15px "Microsoft YaHei",sans-serif';g.fillText(chosen[1],18,25);
 g.fillStyle='#c2b8ac';g.font='12px "Microsoft YaHei",sans-serif';g.fillText(stage.textContent,18,47);
 if(gl.getError())throw Error('GL error');
 return out.toDataURL().split(',')[1]
};let lastTime=performance.now();`);
await p.setContent(src);
const list=JSON.parse(src.match(/skills\.push\(\.\.\.(\[.*\])\);/)[1]);
console.log(await p.evaluate(()=>[document.querySelector('#skillChoice').length,typeof grab]));
for(const [id,name,element,secs] of list.slice(+process.argv[2]||0,+process.argv[3]||77)){
 const dir='Saved/KuroSkills/'+id;fs.mkdirSync(dir,{recursive:true});
 
 const n=await p.evaluate(id=>{let x=document.querySelector('#skillChoice');x.value=id;x.onchange();return +document.querySelector('#progress').max},id);
 for(let j=0;j<n;j+=4){
 let raw=await p.evaluate(i=>grab(i),j);
 fs.writeFileSync(dir+'/'+j+'.png',Buffer.from(raw,'base64'));
 }
 fs.writeFileSync(dir+'/done',String(n));console.log(id,Date.now());
}
}finally{await browser.close()}
})()
