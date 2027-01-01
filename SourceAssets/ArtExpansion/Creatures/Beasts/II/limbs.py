"""Surface breaks on flexor tendons, metacarpals, shoulder and ankle."""
import numpy as np
def reinforce(name,loft,stripe,spur,r,s,a,b,c,d,front,up,lo,foot,skin,thick):
    rept=name in ('HornedToad','IronhideMonitor')
    bare=name in ('OssuaryHound','SkullHound','SkullCrawler')
    tau=np.array
    light=tau(skin)*1.29
    patina=tau(skin)*.69
    def at(t):return a*(1-t)+t*b
    edge=tau([s*thick,0,0])
    # Extensors on both sides of the elbow. The tendon passes forward at the carpus.
    for sign in [-1,1]:
        m=tau([0,0,sign*thick])
        stripe(up,skin,a+m*.491+edge*.631,at(.93)+edge*.344+m*.22,thick*.632,.753,'hide',18)
        for i in range(4):
            shift=sign*(.17+.137*i)
            v=tau([thick*(.61-i*.042)*s,.033,thick*shift])
            q=tau([thick*.28*s,.023,thick*shift*.642])
            loft(lo,light if i!=2 else patina,[(*(b+[0,.014,0]),0),(*(b+v),.019),(*(b*.629+c*.371+v*.89),.017),(*(b*.231+c*.769+q),.009),(*(c+q),.011),(*(c+[0,-.044,0]),0)],9,3)
    pad=.073 if not rept else .088
    stripe(foot,skin,d+[0,.048,-.114],d+[0,.004,.144],pad*1.43,.684)
    for j in range(4):
        off=(j-1.5)*(.079 if bare or rept or name=='MoorlandBull' else .047)
        tip=d+[off,-.042,.151-abs(off)*.32]
        stripe(foot,light,d+[off*.529,.04,-.028],tip,.037,.847)
        stripe(foot,skin,d+[off,.011,.071],tip+[0,-.017,.032],.047,.848)
    if rept:
        for j in range(15):
            t=r(.132,.9);angle=r(-1,1);p=at(t)+tau([s*thick*(1.06-.4*t),0,thick*angle])
            stripe(up,(121,109,51),p-edge*.269,p+edge*.42,r(.021,.049),.811,'hide')

