struct CloudField {
 float noiseScale, coarseStrength, detailStrength, edgeWidth, erosionStrength, erosionScale;
 float erosionTime;
 float2 phaseDirection;
 float hash(float3 p){p=frac(p*.1031);p+=dot(p,p.yzx+33.33);return frac((p.x+p.y)*p.z);}
 float noise(float3 p){float3 i=floor(p),f=frac(p);f=f*f*(3-2*f);
 return lerp(lerp(lerp(hash(i),hash(i+float3(1,0,0)),f.x),lerp(hash(i+float3(0,1,0)),hash(i+float3(1,1,0)),f.x),f.y),
 lerp(lerp(hash(i+float3(0,0,1)),hash(i+float3(1,0,1)),f.x),lerp(hash(i+float3(0,1,1)),hash(i+1),f.x),f.y),f.z);}
 float density(float3 p, bool animateRim){
 float d=min(length((p-float3(-.22,0,.18))/float3(.49,.69,.68)),length((p-float3(.24,0,-.10))/float3(.58,.62,.40)));
 float field=1-d+coarseStrength*(noise(p*noiseScale)-.5)+detailStrength*(noise(p*noiseScale*2)-.5);
 float rim=saturate((field-.05)/edgeWidth);
 if(animateRim && erosionStrength>0 && rim>0 && rim<1){
     // Fixed pocket centers. Local phases change the extent of each bite.
     float3 q=p*erosionScale+float3(5.7,2.1,8.4);
     float pocketField=noise(q);
     float phase=6.2831853*noise(q*.47+3.1)+dot(q.xy,phaseDirection)*.65;
     float growth=.5+.5*sin(phase+erosionTime+.35*sin(phase*1.7+erosionTime*.61));
     float pockets=smoothstep(lerp(.61,.28,growth),lerp(.84,.65,growth),pocketField);
     field-=erosionStrength*edgeWidth*(4*rim*(1-rim))*pockets*lerp(.35,1.8,growth);
 }
 return smoothstep(.05,.05+edgeWidth,field);}
};
CloudField C;
C.noiseScale=max(NoiseScale,.01); C.coarseStrength=ShapeNoise; C.detailStrength=DetailNoise; C.edgeWidth=max(EdgeWidth,.001);
C.erosionStrength=saturate(EdgeErosion); C.erosionScale=max(ErosionScale,.01);
float3 halfBox=max(VolumeExtent,float3(.01,.01,.01));
float heading=radians(FlowDirection);
C.phaseDirection=float2(cos(heading),sin(heading));
C.erosionTime=GameTime*FlowSpeed*.025;
float3 eye=(LWCHackToFloat(GetWorldCameraOrigin(Parameters))-LWCHackToFloat(GetObjectWorldPosition(Parameters)))/halfBox;
float3 dir=-Ray/halfBox;
float3 a=(-1-eye)/(dir+1e-9),b=(1-eye)/(dir+1e-9),lo=min(a,b),hi=max(a,b);
float t=max(0,max(lo.x,max(lo.y,lo.z))),end=min(hi.x,min(hi.y,hi.z));
int steps=clamp((int)round(RaySteps),8,96);
float stepL=max(0,end-t)/steps,trans=1,lightSum=0;
for(int i=0;i<steps;i++){float3 p=eye+(t+(i+.5)*stepL)*dir;float rho=C.density(p,true);
if(rho>.002){float sh=0;for(int j=1;j<=5;j++)sh+=C.density(p+float3(-.07,-.05,.12)*j,false);
float alpha=1-exp(-rho*stepL*.006*max(Density,0));lightSum+=trans*alpha*exp(-max(ShadowStrength,0)*sh);trans*=1-alpha;if(trans<.012)break;}}
float opacity=1-trans,l=lightSum/max(opacity,.001);
float soft=max(BandSoftness,.001);
float3 col=lerp(ShadowColor.rgb,LowMidColor.rgb,smoothstep(LowThreshold-.03*soft,LowThreshold+.03*soft,l));
col=lerp(col,HighMidColor.rgb,smoothstep(MidThreshold-.04*soft,MidThreshold+.04*soft,l));
col=lerp(col,HighlightColor.rgb,smoothstep(HighThreshold-.04*soft,HighThreshold+.04*soft,l));
return float4(col,saturate(opacity*Opacity));
