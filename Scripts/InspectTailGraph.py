import unreal,json
bp=unreal.load_asset('/Game/ArtAsset/Character/MuscularHornedGirl/Gameplay/Animations/MuscularHornedGirl_ABP_Fighter_Manny')
out=[]
for g in bp.get_animation_graphs():
 nodes=g.get_editor_property('nodes'); ns=[]
 for n in nodes:
  d={'name':str(n.get_name()),'class':str(n.get_class().get_name()),'pins':[]}
  for p in n.get_editor_property('pins'):
   links=p.get_editor_property('linked_to')
   d['pins'].append({'name':str(p.get_editor_property('pin_name')),'dir':str(p.get_editor_property('direction')),'links':len(links),'to':[str(x.get_outer().get_name()) for x in links]})
  ns.append(d)
 out.append({'graph':str(g.get_name()),'nodes':ns})
open('D:/JoJoEngine/ProjectAscend/Saved/TailGraph.json','w').write(json.dumps(out,indent=2))
