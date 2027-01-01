"""python tables.py [out]: World/DBTitanPlan.inl from arena_plan, with the circles that stop a body, and a walk test."""
import sys, math, numpy as np, collections, arena_pieces, arena_kit as K, arena_plan as A
from PIL import Image, ImageDraw
SOLID={}
def solids(n):
    if n not in SOLID:
        SOLID[n]=[tuple(s) for s in K.LIST[n](2).solid] if callable(K.LIST[n]) else K.build(n,2).solid
    return SOLID[n]
names=[]; out=[]; rep=[]
place=dict(cathedral=((0,-5),(0,55),"DRAGON",(0,27)),temple=((0,-22),(0,5),"DEMON",(0,4)),terrace=((0,-30),(0,28),"HORNED",(0,6)))
W=[]
for an,fn in A.PLAN.items():
    rows=fn(); lots=[]; rounds=[]; walls=[]
    for n,x,y,r,z,s in rows:
        if n not in names: names.append(n)
        lots.append((names.index(n),x,y,90-r,z,s))
        if n.startswith("boss_fall") or "floor" in n or "bank" in n or "vault" in n or "roof" in n or "lintel" in n: continue
        c,t=math.cos(math.radians(r)),math.sin(math.radians(r))
        for (cen,half,turn) in solids(n):
            bx,by,bz=[v*s for v in cen]; hx,hy,hz=[v*s for v in half]
            if bz-hz+z>2.1 or bz+hz+z<.35: continue      # over the head, or a step
            X,Y=x+c*bx-t*by,y+t*bx+c*by; a=math.radians(r+turn); top=bz+hz+z
            walls.append((X,Y,bz+z,hx,hy,hz,90-(r+turn)))
            # circles along the long side; big masses only along their rim
            ux,uy=(math.cos(a),math.sin(a)),(-math.sin(a),math.cos(a)); L,S=(hx,hy) if hx>=hy else (hy,hx); u,v=(ux,uy) if hx>=hy else (uy,ux)
            rad=min(S,.9); lanes=[0.] if S<=.95 else list(np.linspace(-(S-rad),S-rad,max(2,math.ceil(2*(S-rad)/(1.5*rad))+1)))
            nn=max(1,math.ceil(2*max(0,L-rad)/(1.15*rad))+1)
            for i,d in enumerate(np.linspace(-(L-rad),L-rad,nn) if nn>1 else [0.]):
                for j,e in enumerate(lanes):
                    if 0<i<nn-1 and 0<j<len(lanes)-1: continue
                    rounds.append((X+u[0]*d+v[0]*e,Y+u[1]*d+v[1]*e,rad,min(top,12.)))
    # drop circles hidden in others
    rounds.sort(key=lambda q:-q[2]); keep=[]
    for q in rounds:
        if any(math.hypot(q[0]-k[0],q[1]-k[1])+q[2]<k[2]+.12 and q[3]<=k[3]+.3 for k in keep): continue
        keep.append(q)
    W.append((an,lots,walls,keep))
    def walk(body,start):
        g=.25; N=400; ok=np.ones((N,N),bool); ax=(np.arange(N)-N/2)*g; XX,YY=np.meshgrid(ax,ax+15)
        for x,y,r,h in keep: ok&=(XX-x)**2+(YY-y)**2>(r+body)**2
        i0=(int((start[1]-15)/g+N/2),int(start[0]/g+N/2)); seen=np.zeros_like(ok); dq=collections.deque([i0]); seen[i0]=True
        while dq:
            i,j=dq.popleft()
            for a,b in ((1,0),(-1,0),(0,1),(0,-1)):
                p,q=i+a,j+b
                if 0<=p<N and 0<=q<N and ok[p,q] and not seen[p,q]: seen[p,q]=True; dq.append((p,q))
        return seen,lambda P:bool(seen[int((P[1]-15)/g+N/2),int(P[0]/g+N/2)])
    st,end,_,boss=place[an]; seen,at=walk(.45,st); print(an,len(lots),'pieces',len(walls),'boxes',len(keep),'circles; end',at(end),'boss',at(boss))
    im=Image.fromarray((seen*150+50).astype('u1')).resize((800,800),0); im=im.transpose(1); d=ImageDraw.Draw(im)
    for x,y,r,h in keep: d.ellipse([((x-r)/.25+200)*2,800-((y+r-15)/.25+200)*2,((x+r)/.25+200)*2,800-((y-r-15)/.25+200)*2],outline=0,fill=230)
    rep.append(im)
m=Image.new('L',(2400,800)); [m.paste(i,(800*k,0)) for k,i in enumerate(rep)]; m.save('/tmp/s/walk.png')
f=open(sys.argv[1] if len(sys.argv)>1 else '/tmp/DBTitanPlan.inl','w')
f.write("// Written by tools/arena_tables.py. Arena frame in metres: right, ahead, turn in degrees clockwise from ahead, up.\nconstexpr const TCHAR* ArenaNames[]={"+",".join(f'TEXT("{n}")' for n in names)+"};\n")
def table(kind,name,rows,fmt): f.write(f"constexpr {kind} {name}[]={{\n"+",\n".join("\t"+",".join(fmt(r) for r in rows[i:i+6]) for i in range(0,len(rows),6))+"};\n")
num=lambda v:f"{v:.2f}".rstrip("0").rstrip(".") if abs(v)>.004 else "0"
ix=dict(l=[0],w=[0],r=[0]); L=[];B=[];R=[]
for an,lots,walls,keep in W: L+=lots;B+=walls;R+=keep; ix['l'].append(len(L));ix['w'].append(len(B));ix['r'].append(len(R))
table("FArenaLot","ArenaLots",L,lambda r:"{"+str(r[0])+","+",".join(num(v) for v in r[1:])+"}")
table("FArenaWall","ArenaWalls",B,lambda r:"{"+",".join(num(v) for v in r)+"}")
table("FArenaRound","ArenaRounds",R,lambda r:"{"+",".join(num(v) for v in r)+"}")
for n,k in (("FirstLot","l"),("FirstWall","w"),("FirstRound","r")): f.write(f"constexpr int32 {n}[]={{{','.join(map(str,ix[k]))}}};\n")
f.close()
