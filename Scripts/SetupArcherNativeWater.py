"""Native Jacobi and SMD store density in blue. Alpha is not particle lifetime."""
import unreal as u
lib=u.EditorAssetLibrary
def variant(src,path):
    return u.load_asset(path) if lib.does_asset_exist(path) else lib.duplicate_asset(src,path)
folder='/Game/ArtAsset/VFX/Niagara/Archer/Water/Materials/'
da='/Game/ArtAsset/VFX/Fluids/Character/DA/'
mat=variant(folder+'M_Archer_MintCanvas',folder+'M_Archer_NativeMint')
nodes=[o for o in u.ObjectIterator(u.MaterialExpressionCustom) if o.get_path_name().startswith(mat.get_path_name()+':') and 'FieldTex.GetDimensions' in o.get_editor_property('code')]
assert nodes
# KuroFluid-Archer: celTint = .22. These vectors are authored in display space.
palette={'Shadow':(.0944,.497,.6264),'Body':(.2088,.8048,.8898),
         'Rim':(.5688,.9524,.9688),'Highlight':(.91,1.,1.),'Glow':(.1576,.8072,.9332)}
for v in u.ObjectIterator(u.MaterialExpressionVectorParameter):
    if not v.get_path_name().startswith(mat.get_path_name()+':'): continue
    name=str(v.get_editor_property('parameter_name'))
    if name in palette:v.set_editor_property('default_value',u.LinearColor(*palette[name],1.))
for node in nodes: node.set_editor_property('code',"""
struct WaterHeight
{
    float sample9(Texture2D tex, SamplerState smp, float2 p, float2 px)
    {
        float sum=0;
        [unroll] for(int i=-1;i<=1;i++)
        [unroll] for(int j=-1;j<=1;j++)
            sum+=(2-abs(i))*(2-abs(j))*Texture2DSampleLevel(tex,smp,p+float2(i,j)*px*2.2,0).b;
        float d=max(sum/16-.02,0.);
        return d/(.3+d*.9);
    }
};
WaterHeight surface;
uint w,h; FieldTex.GetDimensions(w,h);
float2 px=1.0/float2(w,h);
float d=Texture2DSampleLevel(FieldTex,FieldTexSampler,UV,0).b;
float cover=smoothstep(.075,.105,d);
if(cover<=.001)return 0;
float2 dx=float2(px.x,0)*2.5,dy=float2(0,px.y)*2.5;
float l=surface.sample9(FieldTex,FieldTexSampler,UV-dx,px);
float r=surface.sample9(FieldTex,FieldTexSampler,UV+dx,px);
float t=surface.sample9(FieldTex,FieldTexSampler,UV-dy,px);
float b=surface.sample9(FieldTex,FieldTexSampler,UV+dy,px);
float3 N=normalize(float3((l-r)*3.2,(t-b)*3.2,1));
float3 L=normalize(float3(-.45,-.55,.70));
float nl=dot(N,L);
float2 wp=float2(UV.x*w/h,1-UV.y)*14;
float wobble=sin(wp.x*1.15+wp.y*.88+sin(wp.y*.7-View.GameTime*.6))*.085+
             cos(wp.x*.72-wp.y*1.32+View.GameTime*.45)*.065;
float light=nl*.68+(1-d)*.34+wobble;
float mid=smoothstep(.46,.49,light);
float bright=smoothstep(.795,.825,light);
float3 col=lerp(lerp(Shadow.rgb,Body.rgb,mid),Rim.rgb,bright);
float core=smoothstep(.44,.47,d-nl*.28-wobble*1.25);
col=lerp(col,Shadow.rgb*.88,core*(1-bright)*.75);
float spec=dot(N,normalize(L+float3(0,0,1)))*.75+length(N.xy)*.32+wobble*.25;
float thin=1-smoothstep(.145,.265,d);
float rim=smoothstep(.55,.60,(1-N.z)*.85+thin*.65);
col=lerp(col,Rim.rgb,rim*.85);
col=lerp(col,Highlight.rgb,saturate(smoothstep(.892,.917,spec)+thin*.85));
float outline=1-smoothstep(.105,.105+.0143*max(.01,RimStrength/1.6),d);
col=lerp(col,float3(.0422,.2202,.3088),outline*(1-thin*.55)*.85);
float alpha=cover*saturate(1-.01*MintTransparency);
return float4(pow(max(col,0),2.2)*alpha,alpha);
""")
u.MaterialEditingLibrary.recompile_material(mat)
assert lib.save_loaded_asset(mat,False)
preset=variant(da+'DA_FLIP_Archer_Water_Mint',da+'DA_Archer_NativeWater')
# Match the water demo multiplier, not the free-paint feedback.
canvas=variant(da+'DA_Archer_WaterCanvas',da+'DA_Archer_JacobiCanvas')
for key,value in dict(Speed=1.45,Divergence=1.,FlowFeedback=.994*.81,VeloStrength=1.,
                      VeloDirNoise=.45,VeloOffsetY=-.04,VeloAmpNoise=0.,
                      SimEdgeBouncyness=.5,EdgeMaskWidth=.12,FadeDensityAtSimEdge=.25).items():
    canvas.set_editor_property(key,value)
assert lib.save_loaded_asset(canvas,False)
preset.set_editor_property('CanvasPreset',canvas)
preset.set_editor_property('CanvasMaterial',mat)
assert lib.save_loaded_asset(preset,False)
elements=u.load_asset('/Game/Combat/Elements/DA_Elements')
elements.set_editor_property('ArcherWaterPreset',preset)
assert lib.save_loaded_asset(elements,False)
