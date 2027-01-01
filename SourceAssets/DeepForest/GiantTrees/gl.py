import json,os,numpy as np
from scipy.sparse import coo_matrix
from scipy.sparse.csgraph import connected_components
D='/tmp/w/ph'
def prims(k):
    d=f'{D}/{k}'; g=json.load(open(f'{d}/{k}.gltf')); B=[np.memmap(os.path.join(d,b['uri']),'u1','r') for b in g['buffers']]
    def acc(i):
        a=g['accessors'][i]; v=g['bufferViews'][a['bufferView']]; t={5126:'<f4',5125:'<u4',5123:'<u2',5121:'u1'}[a['componentType']]; n={'SCALAR':1,'VEC2':2,'VEC3':3,'VEC4':4}[a['type']]
        o=v.get('byteOffset',0)+a.get('byteOffset',0); assert v.get('byteStride',0) in (0,n*np.dtype(t).itemsize); x=np.frombuffer(B[v['buffer']],t,a['count']*n,o); return x.reshape(-1,n) if n>1 else x
    for m in g['meshes']:
        for p in m['primitives']:
            A=p['attributes']; yield m['name'],g['materials'][p['material']],acc(A['POSITION']),acc(A['NORMAL']),acc(A['TEXCOORD_0']),acc(p['indices']).reshape(-1,3).astype('i8')
def comps(n,I):
    m=coo_matrix((np.ones(len(I)*2,'i1'),(np.r_[I[:,0],I[:,1]],np.r_[I[:,1],I[:,2]])),(n,n)); return connected_components(m,directed=False)
