"""Read exported tracks, apply skinning to low vertices and report ground-level motion."""
from pathlib import Path
from struct import unpack_from
import numpy as np,json
import sys
pattern='SK_*ColonyIV.glb' if '--fourth' in sys.argv else 'SK_*ColonyIII.glb' if '--third' in sys.argv else 'SK_*ColonyII.glb'
for path in sorted(Path(__file__).parent.glob(pattern)):
    raw=path.read_bytes()
    import sys
    if '--preview' in sys.argv:
        from contact import correct
        raw=correct(raw,path)
    size=unpack_from('<I',raw,12)[0]
    g=json.loads(raw[20:20+size])
    def read(i):
        a=g['accessors'][i]
        b=g['bufferViews'][a['bufferView']]
        return np.frombuffer(raw,offset=28+size+b['byteOffset'],dtype={5126:'f',5123:'H'}[a['componentType']],count=b['byteLength']//(2 if a['componentType']==5123 else 4)).reshape(a['count'],-1)
    ibm=read(g['skins'][0]['inverseBindMatrices']).reshape(-1,4,4).transpose(0,2,1)
    n=len(ibm)
    def attr(k):return np.concatenate([read(p['attributes'][k]) for p in g['meshes'][0]['primitives']])
    pos=attr('POSITION')
    low=pos[:,1]<pos[:,1].min()+.015
    w=attr('WEIGHTS_0')[low,:2]
    joints=attr('JOINTS_0')[low,:2]
    p=pos[low]
    oh=np.column_stack([p,np.ones(len(p))])
    summary=[]
    for clip in g['animations']:
        samp=clip['samplers']
        transforms=np.tile(np.eye(4),(len(read(samp[0]['input'])),n,1,1))
        transforms[:,:,:3,3]=[m['translation'] for m in g['nodes'][:n]]
        for ch in clip['channels']:
            idx=ch['target']['node']
            x,y,z,a=read(samp[ch['sampler']]['output']).T
            transforms[:,idx,:3,:3]=np.array([[1-2*(y*y+z*z),2*(x*y-z*a),2*(x*z+y*a)],[2*(x*y+z*a),1-2*(x*x+z*z),2*(y*z-x*a)],[2*(x*z-y*a),2*(y*z+x*a),1-2*(x*x+y*y)]]).transpose(2,0,1)
        for i,node in enumerate(g['nodes'][:n]):
            for c in node.get('children',[]):transforms[:,c]=transforms[:,i]@transforms[:,c]
        skin=transforms@ibm
        out=sum(np.einsum('fnij,nj->fni',skin[:,joints[:,k],:3],oh)*w[None,:,k,None] for k in range(2))
        assert np.isfinite(out).all()
        h=out[:,:,1]
        near=h<.013
        delta=np.linalg.norm(np.diff(out[:,:,[0,2]],axis=0),axis=2)
        slip=np.where(near[1:]&near[:-1],delta,0).sum(0).max()
        if '--full' in sys.argv:
            all_j=attr('JOINTS_0')
            all_w=attr('WEIGHTS_0')
            lowest=1e10
            # Rigid sections use a single matrix per joint and key. Keep weighted seams exact.
            assert np.all(all_w[:,2:]==0)
            rigid=all_w[:,1]==0
            for idx in np.unique(all_j[rigid,0]):
                pts=pos[rigid & (all_j[:,0]==idx)]
                for start in range(0,len(pts),4096):
                    chunk=pts[start:start+4096]
                    heights=skin[:,idx,1,:3]@chunk.T+skin[:,idx,1,3,None]
                    lowest=min(lowest,float(heights.min()))
            seam=np.flatnonzero(~rigid)
            for start in range(0,len(seam),2048):
                sl=seam[start:start+2048]
                homogeneous=np.column_stack((pos[sl],np.ones(len(sl))))
                rows=sum(np.einsum('fnj,nj->fn',skin[:,all_j[sl,k],1,:],homogeneous)*all_w[sl,k] for k in range(2))
                lowest=min(lowest,float(rows.min()))
            if '--third' in sys.argv or '--fourth' in sys.argv:assert lowest>=0,(path,clip['name'],lowest)
            assert np.isfinite(lowest)
            summary.append('full %.2f cm'%(100*lowest))
        summary.append('%s %.1f %.1f'%(clip['name'].split('_')[-1],100*h.min(),100*slip))
    print(path.stem,' / '.join(summary))

