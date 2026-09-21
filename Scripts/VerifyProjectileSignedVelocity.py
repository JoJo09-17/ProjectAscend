"""PIE regression: signed/legacy decoder equivalence and signed RT readback."""
import unreal,json
from pathlib import Path
out=Path(unreal.Paths.project_saved_dir())/'ProjectileCanvas'
w=unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_game_world()
assert w
c=unreal.GameplayStatics.get_player_pawn(w,0).get_component_by_class(unreal.FluidNinjaCppComponent)
rt=c.get_editor_property('InputRenderTarget')
m=c.get_editor_property('MI_CompositeAndGradient')
assert c.get_editor_property('SignedVelocityRenderTargetInput')
assert m.get_scalar_parameter_value('SignedVelocityRTInput')==1.0
parts=(out/'signed_action.txt').read_text().split()
if parts[0]=='decoder':
    sample=unreal.RenderingLibrary.create_render_target2d(w,256,256,unreal.TextureRenderTargetFormat.RTF_RGBA16F)
    result=unreal.RenderingLibrary.create_render_target2d(w,256,256,unreal.TextureRenderTargetFormat.RTF_RGBA16F)
    records=[]
    try:
        m.set_texture_parameter_value('TextureAdd2',sample)
        for vx,vy in [(0,0),(.125,-.125),(-.125,.125)]:
            pair=[]
            for signed in [False,True]:
                bias=0 if signed else .5
                unreal.RenderingLibrary.clear_render_target2d(w,sample,unreal.LinearColor(vx+bias,vy+bias,.25,1))
                m.set_scalar_parameter_value('SignedVelocityRTInput',float(signed))
                unreal.RenderingLibrary.draw_material_to_render_target(w,result,m)
                values=unreal.RenderingLibrary.read_render_target_raw_pixel_area(w,result,96,96,160,160,normalize=False)
                pair.append([[getattr(v,k) for k in 'rgba'] for v in values])
            error=max(abs(a-b) for old,new in zip(*pair) for a,b in zip(old,new))
            assert error<.002,(vx,vy,error)
            records.append({'velocity':[vx,vy],'max_error':error})
    finally:
        m.set_texture_parameter_value('TextureAdd2',rt)
        m.set_scalar_parameter_value('SignedVelocityRTInput',1.0)
    report={'decoder_equivalence':records}
else:
    sx=rt.get_editor_property('size_x');sy=rt.get_editor_property('size_y')
    pixels=unreal.RenderingLibrary.read_render_target_raw_pixel_area(w,rt,0,0,sx,sy,normalize=False)
    bg=[p for p in pixels if abs(p.b)<1e-6]
    assert bg
    max_bg=max(max(abs(p.r),abs(p.g)) for p in bg)
    assert max_bg<1e-5,max_bg
    mass=sum(p.b for p in pixels)
    label=parts[0]
    assert mass==0 if label=='zero' else mass>0
    writers=[]
    for orb in unreal.GameplayStatics.get_all_actors_of_class(w,unreal.AscendEnergyOrb):
        fx=orb.get_component_by_class(unreal.NiagaraComponent)
        if fx.is_active() and fx.get_variable_float('NinjaCanvasEnabled')[0]>.5:
            writers.append(orb.get_name())
    assert len(writers)=={'zero':0,'single':1,'two':2,'multiple':3}[label],writers
    report={'label':label,'background_max_abs_velocity':max_bg,'density_mass':mass,
            'velocity_min':[min(getattr(p,k) for p in pixels) for k in 'rg'],
            'velocity_max':[max(getattr(p,k) for p in pixels) for k in 'rg'],
            'writers':writers,'rt':rt.get_path_name(),'signed_decode':m.get_scalar_parameter_value('SignedVelocityRTInput')}
(out/('signed_'+parts[0]+'_verified.json')).write_text(json.dumps(report,indent=2))
print(json.dumps(report))
