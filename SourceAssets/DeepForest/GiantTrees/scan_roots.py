"""Cuts the bare roots out of the scanned forest floor, so they can lie on our own soil. python scan_roots.py <scan folder> <out folder>"""
import sys,os,glob,numpy as np
sys.path.insert(0,'/tmp/w'); 
from gl import prims
from scipy import ndimage as nd
import bpy
from PIL import Image
S,OUT=sys.argv[1:3]; G=[]
os.makedirs(OUT,exist_ok=True); strip=Image.new('RGB',(2048,1024)); strin=Image.new('RGB',(2048,1024))
for j,(name,m,P,N,U,I) in enumerate(prims('pine_roots')):
    k=name[-1] if name[-1] in 'ab' else 'ab'[j]; P=P.astype('f8'); h=P[:,1]; lo=P[:,[0,2]].min(0); n=220; cell=(P[:,[0,2]].max(0)-lo).max()/n; g=((P[:,[0,2]]-lo)/cell).astype(int); H=np.full((n+2,n+2),np.nan); o=np.argsort(-h); H[g[o,0],g[o,1]]=h[o]
    M=np.where(np.isnan(H),9,H); base=nd.minimum_filter(M,17); base=np.where(base>8,np.nanmedian(H),base); base=nd.gaussian_filter(base,6); rise=h-base[g[:,0],g[:,1]]
    print(name,'rise',np.percentile(rise,[5,50,75,90,97,100]).round(3),flush=True)
    T=(.040,.029)[j]; keep=(rise[I]>T).sum(1)>=2
    from scipy.sparse.csgraph import connected_components; from scipy.sparse import coo_matrix
    # weld by position first: scans are split along texture seams
    q,inv=np.unique(np.round(P,5),axis=0,return_inverse=True); W=inv.reshape(-1)[I]; F=W[keep]; c=coo_matrix((np.ones(len(F)*2),(np.r_[F[:,0],F[:,1]],np.r_[F[:,1],F[:,2]])),(len(q),)*2); _,l=connected_components(c,directed=False); s=np.bincount(l[F[:,0]],minlength=l.max()+1); K=np.where(keep)[0][s[l[F[:,0]]]>350]; print('kept',len(K),'of',len(I))
    used=np.unique(I[K]); mp=np.full(len(P),-1); mp[used]=np.arange(len(used)); y=np.where(rise>T,rise-T+.004,-.03)
    me=bpy.data.meshes.new('r'+k); ctr=(P.max(0)+P.min(0))/2; me.from_pydata([(P[v,0]-ctr[0],-(P[v,2]-ctr[2]),y[v]) for v in used],[],mp[I[K]].tolist()); uv=me.uv_layers.new(name='UVMap'); uv.data.foreach_set('uv',np.stack([(U[I[K]].reshape(-1,2)[:,0]+j)/2,1-U[I[K]].reshape(-1,2)[:,1]],1).ravel().astype('f4'))
    ob=bpy.data.objects.new('r'+k,me); bpy.context.collection.objects.link(ob); d=ob.modifiers.new('w','WELD'); d.merge_threshold=.0004; d=ob.modifiers.new('d','DECIMATE'); d.ratio=min(1,3200/len(K)); dg=bpy.context.evaluated_depsgraph_get(); e=ob.evaluated_get(dg).to_mesh(); e.calc_loop_triangles()
    v=np.array([x.co for x in e.vertices]); t=np.array([x.vertices for x in e.loop_triangles]); lp=np.array([x.loops for x in e.loop_triangles]).ravel(); uu=np.zeros(len(e.loops)*2,'f4'); e.uv_layers[0].data.foreach_get('uv',uu); uu=uu.reshape(-1,2)[lp]; no=np.zeros(len(e.vertices)*3,'f4'); e.vertices.foreach_get('normal',no); no=no.reshape(-1,3)[t.ravel()]; vv=v[t.ravel()]
    A=np.hstack([vv,no,uu]).round(5); a,iv=np.unique(A,axis=0,return_inverse=True); f=iv.reshape(-1,3); np.savez(f'{OUT}/rootscan{j}.npz',v=np.stack([a[:,0],a[:,2],-a[:,1]],1),n=np.stack([a[:,3],a[:,5],-a[:,4]],1),u=np.stack([a[:,6],1-a[:,7]],1),i=f); print('tris',len(f),'size',np.ptp(v,axis=0).round(2))
    for kind,st in (('diff',strip),('nor_gl',strin)): st.paste(Image.open(glob.glob(f'{S}/pine_roots/textures/*_{k}_{kind}*')[0]).convert('RGB').resize((1024,1024),Image.LANCZOS),(j*1024,0))
strip.save(OUT+'/forest_roots_diff.jpg',quality=93); strin.save(OUT+'/forest_roots_nor.jpg',quality=95)
