ibm=[]
for name,(parent,p) in bones.items():
    node=dict(name=name,translation=(p-bones[parent][1] if parent else p).tolist())
    if parent:nodes[list(bones).index(parent)].setdefault('children',[]).append(len(nodes))
    nodes.append(node)
    M=np.eye(4);M[3,:3]=-p;ibm.append(M.flatten())
N=512 if low else 1024
rng=np.random.default_rng(seed)
def noise(x,y):
    return np.asarray(Image.fromarray(rng.standard_normal((y,x)).astype('f')).resize((N,N),Image.Resampling.BICUBIC))
def texture(data,name):
    out=io.BytesIO()
    Image.fromarray(np.clip(data,0,255).astype('uint8')).save(out,'PNG',compress_level=2)
    images.append(dict(name='T_'+model[3:]+'_'+name,bufferView=view(out.getvalue()),mimeType='image/png'))
    textures.append(dict(source=len(images)-1))
    return dict(index=len(images)-1)
field=sum(noise(i,i)*f for i,f in [(12,.24),(47,.22),(154,.26),(362,.26),(795,.18)])
field-=np.exp(-abs(noise(56,56)+field*.24)*12)*.63
field+=noise(N,N)*.13
field+=noise(360,49)*.18
if tree:field+=noise(170,9)*.26+noise(490,32)*.17
else:
    y,x=np.indices((N,N),dtype='f')
    field+=np.sin(125.66*y/N+3*noise(9,9))*.07
    field-=.44*np.exp(-abs(noise(119,109))*8)
for k in range(2):
    for i in range(16):
        blend=(field[i]-field[-i-1])*(.5*(1-i/16)**2)
        field[i]-=blend
        field[-i-1]+=blend
    field=field.T
albedo=texture(np.repeat((224+field*47)[:,:,None],3,2),'Hide')
dy,dx=np.gradient(field)
norm=texture(unit(np.stack([-dx,-dy,np.ones_like(dx)*.69],2))*127+128,'Normal')
orm=texture(np.stack([235+field*26,198+field*52,np.zeros_like(field)],2),'ORM')

for m,sections in parts.items():
    attrs,faces=zip(*sections)
    val=[np.concatenate(x) for x in zip(*attrs)]
    assert np.allclose(val[-1].sum(axis=1),1)
    indices=np.concatenate([z+off for z,off in zip(faces,np.cumsum([0]+[len(q[0]) for q in attrs]))]).flatten()
    attr={name:write(x,'H' if j==4 else 'f',j==0) for j,(name,x) in enumerate(zip(['POSITION','NORMAL','TEXCOORD_0','COLOR_0','JOINTS_0','WEIGHTS_0'],val))}
    prims.append(dict(attributes=attr,indices=write(indices,'I'),material=len(mats)))
    pbr=dict(metallicFactor=.88 if m=="steel" else 0,roughnessFactor=dict(hide=.87,hair=1,steel=.44,wet=.26,bone=.81,glow=.14)[m])
    mat=dict(name='M_'+model[3:]+'_'+m,pbrMetallicRoughness=pbr)
    if m=='glow':mat.update(emissiveFactor=((A(glow)/255)**2.2).tolist())
    else:
        pbr.update(baseColorTexture=albedo,metallicRoughnessTexture=orm)
        if m=="steel":pbr.pop("metallicRoughnessTexture")
        mat.update(normalTexture=dict(**norm,scale=.59),occlusionTexture=orm)
    mats.append(mat)
    print(m,len(indices)//3)
nodes.append(dict(mesh=0,name=model,skin=0))
doc=dict(asset=dict(version='2.0'),scene=0,scenes=[dict(nodes=[0,len(bones)])],nodes=nodes,meshes=[dict(name=model,primitives=prims)],skins=[dict(skeleton=0,joints=list(range(len(bones))),inverseBindMatrices=write(ibm))],materials=mats,textures=textures,images=images,accessors=acc,bufferViews=views,buffers=[dict(byteLength=len(buf))])
doc['animations']=gait(model[3:],bones,write)
doc['buffers'][0]['byteLength']=len(buf)
js=json.dumps(doc).encode();js+=b' '*(-len(js)%4)
path=Path(__file__).with_name(model+('_Low' if low else '')+'.glb')

path.write_bytes(struct.pack('<4sIII4s',b'glTF',2,len(js)+len(buf)+28,len(js),b'JSON')+js+struct.pack('<I4s',len(buf),b'BIN\0')+buf)
