import sys; from music import *
from equal import solve
def organ():
    t=np.arange(20*sr)/sr; o=0
    for f in(110,165,220,277): o=o+sum(np.cos(2*np.pi*f*k*t)/k**.7 for k in range(1,14))
    o=o*(.6+.4*np.sin(2*np.pi*.4*t)); o/=np.abs(o).max(); f=np.tanh(4*o+.6)-np.tanh(.6)  # fuzz assimetrico
    f=o*.7+.3*f; f-=f.mean(); f/=np.abs(f).max(); return np.stack([f,f],1).astype(np.float32)
def j(a):
    n,d=a;x=SEG[n];r=[]
    for m in(0,1): y=run(x,sr,d,ov={18:m})[0].astype(float); r.append((M.integrated_loudness(y),sdr(x,y)[0],tp(y),y.mean()))
    return n,d,r
if __name__=='__main__':
    N=list(NAMES)
    for n in N: SEG[n]=clip_seg(n)
    SEG['orgao']=organ(); N.append('orgao')
    for n in N: x=SEG[n]; print(n,'picos entrada',round(float(x.max()),3),round(float(x.min()),3))
    with ProcessPoolExecutor(4) as ex:
        for n,d,r in ex.map(j,[(n,d) for n in N for d in(4,8,12)]): print(f'{n:10s} +{d:<2} sim {r[0][0]:.2f} LUFS sdr {r[0][1]:.1f} | assim {r[1][0]:.2f} LUFS sdr {r[1][1]:.1f} tp {r[1][2]:.2f} DC {r[1][3]:+.4f} | ganho {r[1][0]-r[0][0]:+.2f} LU')
        T={n:M.integrated_loudness(run(SEG[n],sr,8 if n=='orgao' else 4)[0].astype(float)) for n in N}
    with ProcessPoolExecutor(4) as ex:
        for n,l,d,s,L in ex.map(solve,[(n,l,o,T[n]) for n in N for l,o in(('sim',{}),('assim',{18:1}))]): print(f'volume igual {n:10s} {l:6s} {L:.1f} LUFS drive {d:.1f} sdr {s[0]:.1f} / {s[1]:.1f}')
