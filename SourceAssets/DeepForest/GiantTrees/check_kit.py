"""Checks the built files: every piece, level and material is there, corners point at real vertices, no bad numbers. Prints heights for the planting table."""
import json,struct,sys,numpy as np
D=sys.argv[1]; bad=0; T=0
for f in ('GiantTrees','HauntedTrees','ExtraTrees'):
    b=open(f'{D}/{f}.glb','rb').read(); n=struct.unpack('<I',b[12:16])[0]; g=json.loads(b[20:20+n]); B=b[28+n:]
    def acc(i): a=g['accessors'][i]; v=g['bufferViews'][a['bufferView']]; k={'SCALAR':1,'VEC2':2,'VEC3':3,'VEC4':4}[a['type']]; return np.frombuffer(B,{5126:'<f4',5125:'<u4'}[a['componentType']],a['count']*k,v['byteOffset']).reshape(-1,k)
    names=[m['name'] for m in g['meshes']]
    for m in g['meshes']:
        lo,hi,t,mats=np.full(3,9e9),np.full(3,-9e9),0,[]
        for p in m['primitives']:
            A=p['attributes']; P,N,C,I=acc(A['POSITION']),acc(A['NORMAL']),acc(A['COLOR_0']),acc(p['indices']); mats.append(g['materials'][p['material']]['name']); lo=np.minimum(lo,P.min(0)); hi=np.maximum(hi,P.max(0)); t+=len(I)//3
            L=np.linalg.norm(N,axis=1); e=[not np.isfinite(P).all(),not np.isfinite(N).all(),I.max()>=len(P),(L<.5).mean()>.002,not np.isfinite(acc(A['TEXCOORD_0'])).all()]
            if any(e): print('BAD',m['name'],mats[-1],e,(L<.5).sum()); bad+=1
        k=m['name']
        if '_lod' not in k: T+=t; print('%-10s %6d tris  y %.0f..%.0f cm  wide %.1f m  %s  levels %d'%(k,t,lo[1]*100,hi[1]*100,max(hi[0]-lo[0],hi[2]-lo[2]),','.join(x[3:] for x in mats),sum(x.startswith(k+'_lod') for x in names)))
print('bad',bad,'full detail total',T)
