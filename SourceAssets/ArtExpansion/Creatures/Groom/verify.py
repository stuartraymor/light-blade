from groom import D,B,OUT,parse,read,Image,io,np
doc,buf=parse(OUT)
assert doc['animations']==D['animations'] and doc['skins']==D['skins']
for clip in doc['animations']:
    for sample in clip['samplers']:
        for i in ['input','output']:
            assert np.array_equal(read(sample[i]),read(sample[i],doc,buf))
total=0
for p in doc['meshes'][0]['primitives']:
    I=read(p['indices'],doc,buf);total+=len(I)//3
    vals={k:read(i,doc,buf) for k,i in p['attributes'].items()}
    assert I.max()<len(vals['POSITION'])
    assert np.allclose(vals['WEIGHTS_0'].sum(1),1,atol=.0001)
    assert vals['JOINTS_0'].max()<len(doc['skins'][0]['joints'])
    assert np.allclose(np.linalg.norm(vals['NORMAL'],axis=1),1,atol=.0001)
    if p['material']==4:
        for i in p['attributes'].values():assert np.array_equal(read(i),read(i,doc,buf))
assert total<780000
img=doc['images'][-1]
view=doc['bufferViews'][img['bufferView']]
start=view['byteOffset']
im=Image.open(io.BytesIO(buf[start:start+view['byteLength']]))
assert im.size==(2048,2048) and im.mode=='RGBA'
alpha=np.asarray(im)[:,:,3]
print('Triangles',total,'clips',len(doc['animations']),'masked coverage',float((alpha>92).mean()))
