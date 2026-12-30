# compara a loudness IGUAL: acha o drive que da o mesmo LUFS e mede a distorcao
import sys; from music import *
def solve(a):
    n,label,ov,target=a; x=SEG[n]
    f=(lambda d:conventional(x,sr,d,ov)[0]) if label.startswith('conv') else (lambda d:run(x,sr,d,ov=ov)[0])
    lo,hi=0,16
    for _ in range(9):
        m=(lo+hi)/2; y=f(m)
        if M.integrated_loudness(y.astype(float))<target: lo=m
        else: hi=m
    return n,label,m,sdr(x,y),M.integrated_loudness(y.astype(float))
if __name__=='__main__':
    from scipy.signal import tf2zpk
    T={}
    for n in NAMES: SEG[n]=clip_seg(n); T[n]=M.integrated_loudness(run(SEG[n],sr,4)[0].astype(float))
    C=[('conv50',50),('conv200',200),('novo',{}),('sem platf.',{9:1e9}),('ch800',{9:800}),('ch250',{9:250}),('relx1.6',{0:350,1:200,2:110,3:56}),('rel/2',{0:110,1:65,2:35,3:18}),('budget2',{8:2.}),('sem clip',{8:0.})]
    with ProcessPoolExecutor(4) as ex:
        R=list(ex.map(solve,[(n,l,o,T[n]) for l,o in C for n in T]))
    K=len(T)
    for i in range(0,len(R),K): print(f'{R[i][1]:11s}',' | '.join(f'{n[:6]} drive {d:4.1f} -> {L:.1f} LUFS sdr {s[0]:.1f} (5%: {s[1]:.1f})' for n,_,d,s,L in R[i:i+K]))
    # rotador de fase (Kahn/Tonne): muda o pico das faixas?
    from scipy.signal import lfilter
    for n in T:
        z=SEG[n].astype(float); w=np.tan(np.pi*200/sr); c=(w-1)/(w+1)
        for _ in range(4): z=lfilter([c,1],[1,c],z,axis=0)
        print('rotador de fase',n,f'pico antes {tp(SEG[n]):.2f} depois {tp(z):.2f} dBTP')
