"""Read-only Sunfield GLB postflight. Uses a mapped file and processes one mesh at a time."""
from pathlib import Path
import mmap, struct, json, zlib, sys
import numpy as np

def length(a):
    return np.linalg.norm(a,axis=-1)
def unit(a):
    return a/np.maximum(length(a)[:,None],1e-15)
def angle(a,b):
    return np.degrees(np.arccos(np.clip((unit(a)*unit(b)).sum(axis=1),-1,1)))
def audit(b):
    magic,ver,size,n,tag=struct.unpack_from('<4sIII4s',b)
    assert magic==b'glTF' and ver==2 and size==len(b) and tag==b'JSON'
    g=json.loads(b[20:20+n])
    size,tag=struct.unpack_from('<I4s',b,20+n)
    assert tag==b'BIN\x00' and size==len(b)-28-n and size==g['buffers'][0]['byteLength']
    buf=memoryview(b)[28+n:]
    def view(i):
        v=g['bufferViews'][i]
        a=v.get('byteOffset',0);z=a+v['byteLength']
        assert 0<=a<z<=len(buf) and a%4==0
        return buf[a:z]
    def data(i):
        a=g['accessors'][i]
        dim={'VEC2':2,'VEC3':3,'VEC4':4,'SCALAR':1}[a['type']]
        out=np.frombuffer(view(a['bufferView']),dtype={5126:'<f4',5125:'<u4'}[a['componentType']]).reshape(a['count'],dim)
        assert np.isfinite(out).all()
        return out
    for im in g['images']:
        png=view(im['bufferView'])
        assert png[:8]==b'\x89PNG\r\n\x1a\n'
        off=8
        while off<len(png):
            chunk,kind=struct.unpack_from('>I4s',png,off)
            end=off+8+chunk
            assert zlib.crc32(png[off+4:end])==struct.unpack_from('>I',png,end)[0]
            off=end+4
        assert off==len(png) and kind==b'IEND'
    print(len(g['images']),'PNG CRCs checked')
    print('mesh              tri   badArea badUV badN inverted  sliver>100  maxAspect')
    total=0
    for node in g['nodes']:
        name=node['name']
        for p in g['meshes'][node['mesh']]['primitives']:
            mat=p['material']
            v,n,t,c=[data(p['attributes'][k]) for k in ('POSITION','NORMAL','TEXCOORD_0','COLOR_0')]
            f=data(p['indices']).reshape(-1,3)
            assert len(v)==len(n)==len(t)==len(c) and f.max()<len(v)
            assert c.min()>=0 and c.max()<=1
            a,b,h=v[f].transpose(1,0,2)
            raw=np.cross(b-a,h-a)
            area2=length(raw)
            A,B,H=t[f].transpose(1,0,2)
            det=(B[:,0]-A[:,0])*(H[:,1]-A[:,1])-(B[:,1]-A[:,1])*(H[:,0]-A[:,0])
            aspect=np.maximum.reduce([length(b-a),length(h-a),length(h-b)])**2/np.maximum(area2,1e-20)
            wrong=(raw*n[f].mean(1)).sum(1)<0
            total+=len(f)
            print(f'{name:18s} {len(f):5} {(area2<1e-12).sum():6} {(abs(det)<1e-12).sum():5} {(abs(length(n)-1)>1e-4).sum():5} {wrong.sum():8} {(aspect>100).sum():10} {aspect.max():9.1f}')
            if mat==1:
                # Matching positions across projection boundaries can carry split normals.
                ix=np.lexsort(v.T)
                mask=np.all(np.diff(v[ix],axis=0)==0,axis=1)
                if mask.any():
                    diff=angle(n[ix[1:][mask]],n[ix[:-1][mask]])
                    print('  duplicate seam normals >20 deg',sum(diff>20),'of',len(diff),'peak',round(float(diff.max()),2))
            if mat in [2,3]:
                start=np.flatnonzero(v[:,2]==v[:,2].max());end=np.flatnonzero(v[:,2]==v[:,2].min())
                assert len(start)==len(end)
                local=(v[start]-v[end])[:,:2]
                d=angle(n[start],n[end])
                uv=t[start]-t[end]
                print('  max gap mm %.4f, normal gap deg %.3f, uv mismatch %.6f, color gap %.5f'%(length(local).max()*1000,d.max(),abs(uv-uv.round()).max(),abs(c[start]-c[end]).max()))
    print(len(g['nodes']),'nodes,',total,'triangles')
path=Path(sys.argv[1]) if len(sys.argv)>1 else Path(__file__).resolve().parents[1]/'Grasslands'/'Sunfield.glb'
with path.open('rb') as file, mmap.mmap(file.fileno(),0,access=mmap.ACCESS_READ) as buf:
    audit(buf)
