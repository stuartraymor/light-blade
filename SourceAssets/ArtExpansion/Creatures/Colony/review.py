"""Software render of the GLB bind pose. No Unreal or GL context required."""
from pathlib import Path
from struct import unpack_from
from PIL import Image,ImageDraw
import numpy as np,json
import sys
suffix='IV' if '--fourth' in sys.argv else 'II' if '--second' in sys.argv else ''
targets=sorted(Path(__file__).parent.glob('SK_*Colony'+suffix+'.glb'))
tile=388
canvas=Image.new('RGB',(tile*4,tile*((len(targets)+3)//4)),(64,71,78))
for j,file in enumerate(targets):
    binary=file.read_bytes()
    n=unpack_from('<I',binary,12)[0]
    g=json.loads(binary[20:20+n])
    def read(i):
        a=g['accessors'][i]
        v=g['bufferViews'][a['bufferView']]
        return np.frombuffer(binary,dtype='f' if a['componentType']==5126 else 'I',offset=28+n+v['byteOffset'],count=v['byteLength']//4).reshape(a['count'],-1)
    tris=[];rgb=[]
    for section in g['meshes'][0]['primitives']:
        a=section['attributes']
        ind=read(section['indices']).reshape(-1,3)
        xyz=read(a['POSITION'])[ind]
        tris.append(xyz)
        nrm=read(a['NORMAL'])[ind].mean(1)
        c=read(a['COLOR_0'])[ind].mean(1)
        l=.46+np.maximum(0,nrm@[-.38,.76,.55])*.85+np.maximum(0,nrm@[.33,.83,-.68])*.91
        if g['materials'][section['material']]['name'].endswith('glow'):l[:]=1.8
        rgb.append(np.clip(255*c**.4545*l[:,None],0,255).astype('uint8'))
    xyz=np.vstack(tris);c=np.vstack(rgb)
    # User-facing front +Z. Look down from the front-right.
    front=np.array([.65,.29,.75]);front/=np.linalg.norm(front)
    right=np.cross([0,1,0],front);right/=np.linalg.norm(right)
    down=np.cross(right,front)
    v=xyz@np.stack([right,down,front]).T
    lo,hi=v.min((0,1)),v.max((0,1))
    v=(v-(lo+hi)*.5)*(tile-39)/(hi-lo)[:2].max()
    v[:,:,:2]+=tile*.5
    x=j%4*tile;y=j//4*tile
    sub=Image.new('RGB',(tile,tile),(144,153,154));draw=ImageDraw.Draw(sub)
    vis=np.where(np.cross(v[:,1]-v[:,0],v[:,2]-v[:,0])[:,2]<0)[0]
    for i in vis[np.argsort(v[vis,:,2].mean(1))]:
        draw.polygon(v[i,:,:2].reshape(-1).tolist(),tuple(c[i]))
    draw.text((9,7),file.stem[3:-6-len(suffix)],fill='black')
    canvas.paste(sub,(x,y))
canvas.save(Path(__file__).with_name('Bind'+suffix+'.png'))

