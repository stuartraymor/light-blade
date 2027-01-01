"""Decode each export and inspect forward kinematics against the matching skeletal mesh."""
from motions import A,np,keys,strikes,HERE,read
import sys
def accessor(doc,buf,index):
    a=doc['accessors'][index];v=doc['bufferViews'][a['bufferView']]
    return np.frombuffer(buf[v['byteOffset']:v['byteOffset']+v['byteLength']],{5123:'<u2',5125:'<u4',5126:'<f4'}[a['componentType']]).reshape(a['count'],-1)
def check(name):
    action,buf=read(HERE/('SK_'+name+'.glb'))
    mesh,data=read(HERE.parent/('SK_'+name.split('_')[0]+'.glb'))
    assert 'meshes' not in action and len(action['animations'])==1
    nodes=action['nodes']
    assert nodes==mesh['nodes'][:len(nodes)]
    inv=accessor(action,buf,action['skins'][0]['inverseBindMatrices']).reshape(-1,4,4).transpose(0,2,1)
    assert np.allclose(inv,accessor(mesh,data,mesh['skins'][0]['inverseBindMatrices']).reshape(-1,4,4).transpose(0,2,1))
    clip=action['animations'][0]
    t=accessor(action,buf,clip['samplers'][0]['input']).ravel()
    assert np.all(np.diff(t)>0)
    M=np.broadcast_to(np.eye(4),(len(t),len(nodes),4,4)).copy()
    for i,node in enumerate(nodes):M[:,i,:3,3]=node['translation']
    step=0
    for channel in clip['channels']:
        i=channel['target']['node']
        values=accessor(action,buf,clip['samplers'][channel['sampler']]['output'])
        assert np.isfinite(values).all() and len(values)==len(t)
        if channel['target']['path']=='translation':
            M[:,i,:3,3]=values
            continue
        assert np.allclose(np.linalg.norm(values,axis=1),1,atol=1e-5)
        angle=2*np.degrees(np.arccos(np.clip((values[1:]*values[:-1]).sum(1),-1,1))).max()
        if angle>step:step=angle;fastest=nodes[i]['name']
        x,y,z,w=values.T
        M[:,i,:3,:3]=A([[1-2*(y*y+z*z),2*(x*y-z*w),2*(x*z+y*w)],[2*(x*y+z*w),1-2*(x*x+z*z),2*(y*z-x*w)],[2*(x*z-y*w),2*(y*z+x*w),1-2*(x*x+y*y)]]).transpose(2,0,1)
    for i,node in enumerate(nodes):
        for child in node.get('children',[]):M[:,child]=M[:,i]@M[:,child]
    pose=M@inv
    assert np.allclose(pose[[0,-1]],np.eye(4),atol=1e-5)
    errors=[]
    for i,node in enumerate(nodes):
        if node['name'] in ('bl_foot','br_foot'):
            if name.endswith('Stumble') and node['name']=='bl_foot':continue
            valid=(t<.31)|(t>1.67) if name.endswith('Swoop') else t>=0
            errors.append(np.linalg.norm(M[valid,i,:3,3]-M[0,i,:3,3],axis=1).max())
    print(name,'max ankle drift %.1f mm; max step %.2f degrees at %s'%(max(errors)*1000,step,fastest))
    if '--preview' in sys.argv:
        from PIL import Image,ImageDraw
        tile=Image.new('RGB',(400*4,370),(130,147,163))
        arr=[]
        for prim in mesh['meshes'][0]['primitives']:
            v,n,c,j,w=[accessor(mesh,data,prim['attributes'][a]) for a in ['POSITION','NORMAL','COLOR_0','JOINTS_0','WEIGHTS_0']]
            arr.append((v,n,c,j,w))
        v,n,c,j,w=[np.concatenate(r) for r in zip(*arr)]
        rgba=np.clip((c*(.71+np.clip(n@[-.33,.64,.72],0,1)[:,None]*1.48))**.45*255,0,255).astype('uint8')
        points=np.c_[v,np.ones(len(v))]
        for k,(u,angle) in enumerate([(strikes[name]*.63,.29),(strikes[name],.42),(strikes[name],1.3),(strikes[name]*1.28,.29)]):
            frame=pose[np.argmin(abs(t-u))]
            xyz=sum(np.einsum('ijk,ik->ij',frame[j[:,a],:3],points)*w[:,a,None] for a in [0,1])
            assert np.isfinite(xyz).all()
            C,S=np.cos(angle),np.sin(angle)
            coords=xyz@A([[C,0,S],[0,-1,0],[-S,0,C]])
            scale=min(375/np.ptp(coords[:,0]),340/np.ptp(coords[:,1]))
            xy=((coords[:,:2]-coords[:,:2].min(0))*scale+[10,10]).astype(int)
            pixels=np.zeros((370,400,3),dtype=np.uint8)+[130,147,163]
            idx=np.argsort(coords[:,2])
            for offset in [(0,0),(1,1)]:
                pixels[xy[idx,1]+offset[1],xy[idx,0]+offset[0]]=rgba[idx]
            tile.paste(Image.fromarray(pixels.astype(np.uint8)),(k*400,0))
        return tile
if __name__=='__main__':
    if '--preview' in sys.argv:
        from PIL import Image
        sheet=Image.new('RGB',(1600,370*len(keys)))
        for row,name in enumerate(keys):sheet.paste(check(name),(0,row*370))
        sheet.resize((1200,1387)).save(HERE/'QA.png')
    else:
        for name in keys:check(name)

