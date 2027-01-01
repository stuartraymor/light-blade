"""Retain supplied skin weights and UV atlas. Build three separate costume and hair silhouettes."""
from pathlib import Path
import copy, random
import json,struct,math
f=open('SourceAssets/samples/swordswoman/swordswoman.glb','rb')
f.seek(12);n,kind=struct.unpack('<II',f.read(8));g=json.loads(f.read(n));l,k=struct.unpack('<II',f.read(8));buf=bytearray(f.read(l))
def access(i):
 a=g['accessors'][i]; v=g['bufferViews'][a['bufferView']]
 fmt='<'+{'SCALAR':1,'VEC3':3,'VEC2':2,'VEC4':4}[a['type']]*{5121:'B',5123:'H',5125:'I',5126:'f'}[a['componentType']]
 return a,v.get('byteOffset',0)+a.get('byteOffset',0),fmt
def read(i):
 a,start,fmt=access(i);return list(struct.iter_unpack(fmt,buf[start:start+struct.calcsize(fmt)*a['count']]))
def components(p):
 ix=[t[0] for t in read(p['indices'])]; pts=read(p['attributes']['POSITION'])
 parent=list(range(len(pts)));pos={}
 def find(a):
  while a!=parent[a]:
   parent[a]=parent[parent[a]];a=parent[a]
  return a
 for i,v in enumerate(pts):parent[find(i)]=find(pos.setdefault(v,i))
 for a,b,c in zip(*[iter(ix)]*3):
  parent[find(a)]=find(b);parent[find(b)]=find(c)
 groups={}
 for i in range(len(pts)):groups.setdefault(find(i),[]).append(i)
 for group in groups.values():
  x,y,z=zip(*(pts[i] for i in group));yield group,(min(x),max(x),min(y),max(y),min(z),max(z))

from math import sin,cos,pi,exp
base=copy.deepcopy(g)
original=buf[:]
def replace(i,values):
    a,start,fmt=access(i)
    assert len(values)==a['count']
    for j,row in enumerate(values): struct.pack_into(fmt,buf,start+j*struct.calcsize(fmt),*row)
    if 'min' in a:
        a['min']=list(map(min,zip(*values)))
        a['max']=list(map(max,zip(*values)))

def build(style):
    global g,buf
    g=copy.deepcopy(base);buf=original[:]
    # The original display sword is part of the left hand. Combat equips its own blade.
    for p in g['meshes'][0]['primitives']:
        name=g['materials'][p['material']]['name'][4:]
        attributes=p['attributes']
        pos=read(attributes['POSITION'])
        uv=read(attributes['TEXCOORD_0'])
        skip=set()
        for group,b in components(p):
            lo,hi,bottom,top,back,front=b
            if ((name=='steel' and len(group) in (66,42) and lo>.37)
                or (name=='steel2' and front>.23) or (name=='gold' and lo>.46)
                or (name=='brown' and lo>.41 and len(group)==184)):
                skip.update(group);continue
            for i in group:
                x,y,z=pos[i]
                if name=='face' and z>.03:
                    # Widen the eyes slightly around their centres and soften the pointed chin.
                    u,v=uv[i]
                    cx=.5+math.copysign(.0365/.21,x);cy=1-(1.503-1.405)/.21
                    mask=exp(-((u-cx)/.135)**4-((v-cy)/.094)**4)
                    uv[i]=(u-(u-cx)*.095*mask,v-(v-cy)*.18*mask)
                    x*=1+.075*exp(-((y-1.448)/.035)**2)
                if name.startswith('hair'):
                    t=max(0,min(1,(1.53-y)/.48))
                    if front<.08 and bottom<1.28:
                        # Replace the static sideways wind pose with a curved layered fall.
                        x=x*(1-.62*t)+.043*sin(t*4.1)*t
                        z-=.092*t
                    if z>.068 and abs(x)<.064:
                        y+=.012*exp(-((y-1.526)/.052)**2)
                    if style=='tide':
                        if y<1.46: y=1.46+(y-1.46)*.22
                        x*=1-.47*t
                    if style=='rowan':
                        x*=1-.56*t
                        if z<.01:z-=.045*t
                    uv[i]=(x*4+.5,y*2.3)
                if style!='dawn' and (name in ('white','gold') and back<-.27):
                    y=1.30+(y-1.30)*(.86 if style=='tide' else .39)
                    x*=.78
                pos[i]=(x,y,z)
        if skip:
            a,start,fmt=access(p['indices'])
            indices=[t for t in read(p['indices']) if t[0] not in skip]
            assert len(indices)%3==0
            a['count']=len(indices)
            replace(p['indices'],indices)
        replace(attributes['POSITION'],pos);replace(attributes['TEXCOORD_0'],uv)
    # Fine tapered locks and a crescent or amber clasp. Geometry is skinned to the head.
    meshes={}
    def strand(part,path,width,thick=.42):
        pts,ns,uvs,ix=meshes.setdefault(part,([],[],[],[]))
        for i in range(17):
            t=i/16; x,y,z=path(t);r=width*(.03+sin(pi*(.10+.90*t))**.71)
            j=len(pts)
            for k in range(6):
                a=k*pi/3
                pts.append((x+r*cos(a),y,z+r*thick*sin(a)))
                ns.append((cos(a),0,sin(a)));uvs.append((k/6,t))
                if i:
                    u=j+k;v=j+(k+1)%6
                    ix.extend([(u-6,),(v-6,),(u,),(v-6,),(v,),(u,)])
    rng=random.Random(17)
    for s in (-1,1):
        for i in range(14):
            d=rng.uniform(-.012,.012);h=rng.uniform(.19,.42) if style!='tide' else rng.uniform(.14,.205)
            phase=rng.uniform(-2,2)
            strand('hair2' if i%3==0 else 'hair',lambda t:(s*(.061+d+.025*sin(2.45*t)+.017*t*sin(6*t+phase)),1.61-h*t,.077+d+.012*cos(t*5+phase)+.05*t*t),rng.uniform(.0011,.004))
        for i in range(8):
            d=(i-3)*.004
            strand('hair2' if i%2 else 'hair',lambda t:(s*(.006+.053*t+d+.007*sin(4*t)),1.658-(.131+d)*t,.085+.046*sin(2.4*t)-abs(d)*.5),.0016)
    def add(rows,kind,ctype):
        while len(buf)%4:buf.append(0)
        fmt='<'+{5126:'f',5123:'H'}[ctype]*len(rows[0])
        start=len(buf)
        for row in rows:buf.extend(struct.pack(fmt,*row))
        g['bufferViews'].append(dict(buffer=0,byteOffset=start,byteLength=len(buf)-start,target=34963 if kind=='SCALAR' else 34962))
        a=dict(bufferView=len(g['bufferViews'])-1,count=len(rows),componentType=ctype,type=kind)
        if kind=='VEC3':a.update(min=list(map(min,zip(*rows))),max=list(map(max,zip(*rows))))
        g['accessors'].append(a);return len(g['accessors'])-1
    head=next(i for i,j in enumerate(g['skins'][0]['joints']) if g['nodes'][j]['name']=='head')
    for part,(pts,ns,uvs,ix) in meshes.items():
        mat=next(i for i,m in enumerate(g['materials']) if m['name']=='lbc_'+part)
        attrs=dict(POSITION=add(pts,'VEC3',5126),NORMAL=add(ns,'VEC3',5126),TEXCOORD_0=add(uvs,'VEC2',5126),
                   JOINTS_0=add([(head,0,0,0)]*len(pts),'VEC4',5123),WEIGHTS_0=add([(1.,0.,0.,0.)]*len(pts),'VEC4',5126))
        g['meshes'][0]['primitives'].append(dict(material=mat,attributes=attrs,indices=add(ix,'SCALAR',5123)))
    g['buffers'][0]['byteLength']=len(buf)
    js=json.dumps(g,separators=(',',':')).encode()
    js+=b' '*(-len(js)%4);buf.extend(bytes(-len(buf)%4))
    out=Path('Saved/Cast');out.mkdir(exist_ok=True,parents=True)
    (out/(style+'.glb')).write_bytes(struct.pack('<4sIIII',b'glTF',2,28+len(js)+len(buf),len(js),kind)+js+struct.pack('<II',len(buf),k_glb)+buf)
k_glb=k
for style in ('dawn','tide','rowan'):build(style)
