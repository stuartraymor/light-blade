"""Preview of the kit. python preview.py <close|path|outside|crown> <out> [width samples]"""
import bpy,sys,math,numpy as np,time
from mathutils import Vector,Matrix
MODE,OUT=sys.argv[1:3]; WID,SMP=(int(x) for x in (sys.argv[3:5] or (960,20))); T0=time.time(); K='/tmp/w/kit'
bpy.ops.wm.read_factory_settings(use_empty=True); sc=bpy.context.scene; r=np.random.default_rng(5)
for f in ('GiantTrees','HauntedTrees','ExtraTrees') if MODE in('path','outside') else ('GiantTrees',): bpy.ops.import_scene.gltf(filepath=f'{K}/models/{f}.glb')
src={o.name:o for o in sc.objects if o.type=='MESH'}
IM={}
def img(n,raw=False):
    if n not in IM: IM[n]=bpy.data.images.load(f'{K}/view/{n}'); 
    if raw: IM[n].colorspace_settings.name='Non-Color'
    return IM[n]
def mat(m):
    k=m.name.split('.')[0]; m.use_nodes=True; N,L=m.node_tree.nodes,m.node_tree.links; N.clear(); o=N.new('ShaderNodeOutputMaterial'); b=N.new('ShaderNodeBsdfPrincipled'); L.new(b.outputs[0],o.inputs[0]); b.inputs['Roughness'].default_value=.85; b.inputs['Specular IOR Level'].default_value=.2; vc=N.new('ShaderNodeVertexColor'); vc.layer_name='Color'; uv=N.new('ShaderNodeTexCoord')
    def tex(n,raw=False,s=1.): 
        t=N.new('ShaderNodeTexImage'); t.image=img(n,raw)
        if s!=1.: mp=N.new('ShaderNodeMapping'); mp.inputs['Scale'].default_value=(s,s,s); L.new(uv.outputs['UV'],mp.inputs[0]); L.new(mp.outputs[0],t.inputs[0])
        return t
    def mix(kind,a,c,f=1.):
        x=N.new('ShaderNodeMix'); x.data_type='RGBA'; x.blend_type=kind
        for i,s in ((0,f),(6,a),(7,c)): L.new(s,x.inputs[i]) if hasattr(s,'links') else setattr(x.inputs[i],'default_value',s)
        return x.outputs[2]
    def nm(t,st=1.): n=N.new('ShaderNodeNormalMap'); n.inputs[0].default_value=st; L.new(t.outputs[0],n.inputs[1]); L.new(n.outputs[0],b.inputs['Normal'])
    if k in('DF_Bark','DF_Redwood','DF_Roots'):
        sp=N.new('ShaderNodeSeparateColor'); L.new(vc.outputs[0],sp.inputs[0]); w={'DF_Bark':'forest_bark','DF_Redwood':'forest_redwood','DF_Roots':'forest_roots'}[k]; d=w+'_diff.jpg'; nn=w+'_nor.jpg'
        c=mix('MULTIPLY',tex(d).outputs[0],{'DF_Bark':(.34,.28,.21,1),'DF_Redwood':(1.05,.85,.70,1),'DF_Roots':(1.,.95,.85,1)}[k]); mu=N.new('ShaderNodeMath'); mu.operation='MULTIPLY'; mu.use_clamp=True; mu.inputs[1].default_value=1.5; L.new(sp.outputs[1],mu.inputs[0]); mo=mix('MULTIPLY',tex('moss.jpg',s=2.1 if k!='DF_Roots' else 6).outputs[0],(.80,.74,.50,1)); c=mix('MIX',c,mo,mu.outputs[0]); g=N.new('ShaderNodeCombineColor'); [L.new(sp.outputs[0],g.inputs[i]) for i in range(3)]; L.new(mix('MULTIPLY',c,g.outputs[0]),b.inputs[0]); nm(tex(nn,True),1.3)
    elif k in('DF_Shaft','DF_Glow'): b.inputs['Alpha'].default_value=0 if k=='DF_Shaft' else 1
    else:
        t=tex('leaves.png'); c=mix('MULTIPLY',t.outputs[0],vc.outputs[0]); L.new(c,b.inputs[0]); nm(tex('leaves_nor.png',True),.8); tl=N.new('ShaderNodeBsdfTranslucent'); L.new(c,tl.inputs[0]); mx=N.new('ShaderNodeMixShader'); mx.inputs[0].default_value=.35; L.new(b.outputs[0],mx.inputs[1]); L.new(tl.outputs[0],mx.inputs[2]); tr=N.new('ShaderNodeBsdfTransparent'); gt=N.new('ShaderNodeMath'); gt.operation='GREATER_THAN'; gt.inputs[1].default_value=.4; L.new(t.outputs[1],gt.inputs[0]); m2=N.new('ShaderNodeMixShader'); L.new(gt.outputs[0],m2.inputs[0]); L.new(tr.outputs[0],m2.inputs[1]); L.new(mx.outputs[0],m2.inputs[2]); L.new(m2.outputs[0],o.inputs[0])
for m in bpy.data.materials: mat(m)
for o in src.values(): sc.collection.objects.unlink(o)
gz=(lambda x,y:.10*math.sin(x*.41+y*.73)+.07*math.sin(y*.9-x*.52)) if MODE in('path',) else (lambda x,y:0.)
def put(n,x,y,s=1.,rot=None,sink=0.):
    o=bpy.data.objects.new(n,src[n].data); o.matrix_world=Matrix.Translation((x,y,gz(x,y)-sink))@Matrix.Rotation(r.uniform(0,6.28) if rot is None else rot,4,'Z')@Matrix.Scale(s,4)@src[n].matrix_world.to_3x3().to_4x4(); sc.collection.objects.link(o)
def ground(S,path=None,n=240):
    g=np.linspace(-S,S,n); v=[(x,y,gz(x,y)) for y in g for x in g]; me=bpy.data.meshes.new('g'); me.from_pydata(v,[],[(j*n+i,j*n+i+1,(j+1)*n+i+1,(j+1)*n+i) for j in range(n-1) for i in range(n-1)]); m=bpy.data.materials.new('g'); m.use_nodes=True; N,L=m.node_tree.nodes,m.node_tree.links; tc=N.new('ShaderNodeTexCoord')
    def t(n_,s): a=N.new('ShaderNodeTexImage'); a.image=img(n_); p=N.new('ShaderNodeMapping'); p.inputs['Scale'].default_value=(s,s,s); L.new(tc.outputs['Object'],p.inputs[0]); L.new(p.outputs[0],a.inputs[0]); return a.outputs[0]
    at=me.color_attributes.new('P','FLOAT_COLOR','POINT'); X=np.array(v)
    if path: d=np.abs(X[:,0]-np.array([path(y) for y in X[:,1]])); tr=np.clip(1-(d-.55-.3*np.sin(X[:,1]*1.7))/.9,0,1)
    else: tr=np.zeros(len(X))
    nz=.5+.5*np.sin(X[:,0]*1.1+np.sin(X[:,1]*.8)*2)*np.sin(X[:,1]*.9+np.sin(X[:,0]*.6)*2); c=np.stack([tr,np.clip(.55*nz+.35,0,1)*(1-.8*tr),0*tr,0*tr+1],1); at.data.foreach_set('color',c.astype('f4').ravel()); vc=N.new('ShaderNodeVertexColor'); vc.layer_name='P'; sp=N.new('ShaderNodeSeparateColor'); L.new(vc.outputs[0],sp.inputs[0])
    def mix(a,c,f): x=N.new('ShaderNodeMix'); x.data_type='RGBA'; L.new(f,x.inputs[0]); L.new(a,x.inputs[6]); L.new(c,x.inputs[7]); return x.outputs[2]
    L.new(mix(mix(t('forrest_ground_01_diff.jpg',.25),t('mud_forest_diff.jpg',.25),sp.outputs[0]),t('moss.jpg',.42),sp.outputs[1]),N['Principled BSDF'].inputs[0]); N['Principled BSDF'].inputs['Roughness'].default_value=.95; me.materials.append(m); sc.collection.objects.link(bpy.data.objects.new('g',me))
def sun(e,col,rot,ang=.02,sh=True): l=bpy.data.lights.new('s','SUN'); l.energy=e; l.color=col; l.angle=ang; l.use_shadow=sh; o=bpy.data.objects.new('s',l); o.rotation_euler=rot; sc.collection.objects.link(o)
def man(x,y): bpy.ops.mesh.primitive_cylinder_add(radius=.22,depth=1.75,location=(x,y,.87)); m=bpy.data.materials.new('man'); m.use_nodes=True; m.node_tree.nodes['Principled BSDF'].inputs[0].default_value=(.6,.1,.03,1); bpy.context.object.data.materials.append(m)
w=bpy.data.worlds.new('w'); sc.world=w; w.use_nodes=True; bg=w.node_tree.nodes['Background']; cam=bpy.data.cameras.new('c'); co=bpy.data.objects.new('c',cam); sc.collection.objects.link(co); sc.camera=co; cam.clip_end=6000
def look(a,b,lens): co.location=a; co.rotation_euler=(Vector(b)-Vector(a)).to_track_quat('-Z','Y').to_euler(); cam.lens=lens
sc.render.engine='CYCLES'; c=sc.cycles; c.samples=SMP; c.use_denoising=True; c.max_bounces=3; c.transparent_max_bounces=24; sc.view_settings.view_transform='AgX'; sc.view_settings.look='AgX - Medium High Contrast'; asp=.5625
def lit(k=1.): sun(5*k,(1,.92,.78),(.75,.25,.5)); bg.inputs[0].default_value=(.55,.65,.75,1); bg.inputs[1].default_value=.75*k
if MODE=='close': ground(60); put('ancient0',0,0,1,.4); man(4.5,-6.5); [put(n,x,y) for n,x,y in (('fernbig0',-4,-6),('fernbig1',-2.4,-7),('tangle0',3,-8.3),('rootscan0',-.5,-8.8),('rootscan1',6.5,-8.5),('mosstuft0',1,-9.5),('litter0',2,-9.7),('creeper0',-1.6,-9.6),('debris0',4.4,-9.6),('ivybed',-5,-8.4))]; lit(1.3); look((.6,-13.5,2.),(.4,0,3.1),24)
elif MODE=='floor':
    ground(30); lit(1.6); L=['fernbig0','fernbig1','shrub0','ivybed','creeper0','mosstuft0','litter0','litter1','debris0','tangle0','tangle1','tangle2','rootscan0','rootscan1','log0']
    for i,n in enumerate(L): put(n,(i%5-2)*2.6,(i//5)*3.2,1 if n!='log0' else .5,.5)
    look((0,-5.6,4.2),(0,2.6,.0),27)
elif MODE=='crown': ground(200); put('ancient0',-16,0); put('canopy0',10,0); put('ancient1',38,4); put('titan0',70,10); man(-2,-9); lit(1.2); look((26,-95,18),(26,0,33),26)
elif MODE=='outside':
    ground(900,n=60); T=[(x,y) for x,y in r.uniform((-420,120),(420,620),(2600,2))]
    for x,y in T: q=r.random(); put(('canopy%d_lod3'%r.integers(3)) if q<.86 else 'ancient%d_lod3'%r.integers(3),x,y,r.uniform(.85,1.25))
    for x,y in ((-190,170),(-95,210),(-20,150),(70,230),(150,165),(235,240),(-260,300),(20,330),(130,390)): put('titan%d_lod2'%r.integers(2),x,y,r.uniform(.92,1.08))
    man(0,8); lit(1.3); look((0,0,2.),(0,200,38),24)
else:
    P=lambda y:1.1*math.sin(y*.12); ground(70,P); S=[]
    for n,x,y,s,a in (('ancient0',-6.8,8.,1,2.6),('ancient2',6.6,12,1,.3),('ancient3',-8.4,24,1,1.2),('ancient1',9.5,29,1.,4.),('ancient4',-6,40,1,2.),('titan0',17,20,.9,0),('titan1',-20,36,.9,0)): put(n,x,y,s,a,.2); S.append((x,y,6.))
    for i in range(520):
        x,y=r.uniform(-48,48),r.uniform(-20,85)
        if abs(x-P(y))<4.6 or (18<y<60 and r.random()<.35) or math.hypot(x,y+5)<6 or any(math.hypot(x-a,y-b)<d for a,b,d in S): continue
        S.append((x,y,3.6)); q=r.random(); put(('ancient%d_lod1'%r.integers(3)) if q<.13 else 'canopy%d_lod1'%r.integers(3),x,y,r.uniform(.85,1.15),None,.2)
    Q=['fernbig0','fernbig1','ivybed','creeper0','mosstuft0','litter0','litter1','debris0','tangle0','tangle1','tangle2','rootscan0','rootscan1','shrub0']; WI=[.17,.17,.08,.11,.17,.10,.08,.02,.02,.015,.02,.01,.01,.025]
    for i in range(4200):
        x,y=r.uniform(-15,15),r.uniform(-3.5,34); d=abs(x-P(y)); n=r.choice(Q,p=WI)
        if d<.75 and n not in('litter0','litter1','debris0','tangle0','tangle2','rootscan0','rootscan1','creeper0'): continue
        if (d<.9 and n=='creeper0') or (n[:4]=='fern' and d<1.5) or (n=='shrub0' and d<4): continue
        put(n,x,y,r.uniform(.6,1.1)*(.6 if n[:4]=='fern' and d<2.2 else 1),None,.015)
    sun(26,(1,.86,.62),(-.62,.72,0),.01); sun(1.1,(.8,.95,.8),(.3,.2,0),.5,False); sun(1.2,(1,.93,.78),(1.2,0,-.5),.5,False); bg.inputs[0].default_value=(.45,.52,.40,1); bg.inputs[1].default_value=1.7; look((0,-6.8,1.75),(.3,12,3.6),23); sc.view_settings.exposure=.9
    N,L=w.node_tree.nodes,w.node_tree.links; lp=N.new('ShaderNodeLightPath'); b2=N.new('ShaderNodeBackground'); b2.inputs[0].default_value=(.20,.21,.14,1); b2.inputs[1].default_value=.5; mx=N.new('ShaderNodeMixShader'); L.new(lp.outputs[0],mx.inputs[0]); L.new(bg.outputs[0],mx.inputs[1]); L.new(b2.outputs[0],mx.inputs[2]); L.new(mx.outputs[0],N['World Output'].inputs[0])
    for m in list(bpy.data.materials):          # haze that thickens with distance
        o=m.node_tree and m.node_tree.nodes.get('Material Output')
        if not o or not o.inputs[0].links or m.name.startswith('DF_Shaft'): continue
        N,L=m.node_tree.nodes,m.node_tree.links; sk=o.inputs[0].links[0].from_socket; tr=[n for n in N if n.type=='MIX_SHADER' and n.inputs[1].links and n.inputs[1].links[0].from_node.type=='BSDF_TRANSPARENT']; c=N.new('ShaderNodeCameraData'); d=N.new('ShaderNodeMath'); d.operation='MULTIPLY_ADD'; d.inputs[1].default_value=-1/95; d.inputs[2].default_value=9/95; e=N.new('ShaderNodeMath'); e.operation='EXPONENT'; u=N.new('ShaderNodeMath'); u.operation='SUBTRACT'; u.inputs[0].default_value=1; u.use_clamp=True; em=N.new('ShaderNodeEmission'); em.inputs[0].default_value=(.075,.08,.05,1); mx=N.new('ShaderNodeMixShader'); L.new(c.outputs['View Distance'],d.inputs[0]); L.new(d.outputs[0],e.inputs[0]); L.new(e.outputs[0],u.inputs[1]); L.new(u.outputs[0],mx.inputs[0]); L.new(em.outputs[0],mx.inputs[2])
        if tr: L.new(tr[0].inputs[2].links[0].from_socket,mx.inputs[1]); L.new(mx.outputs[0],tr[0].inputs[2])
        else: L.new(sk,mx.inputs[1]); L.new(mx.outputs[0],o.inputs[0])
sc.render.resolution_x=WID; sc.render.resolution_y=int(WID*asp); sc.render.filepath=OUT; print('setup',round(time.time()-T0)); bpy.ops.render.render(write_still=True); print('done',round(time.time()-T0))
