# Musica sem agudos (corte em 1,5 kHz): o que aparece acima de 3 kHz foi criado pelo limiter. Mesmo volume entre versoes.
# uso: python3 test/crackle_music.py pasta/ LUFS-extra
import sys; from music import *; from scipy.signal import firwin,fftconvolve
H=firwin(1023,1500,fs=sr,window=('kaiser',12)); HI=firwin(1023,3000,fs=sr,pass_zero=False,window=('kaiser',12))
def burst(y): e=sum(fftconvolve(y[:,c].astype(float),HI,'same')**2 for c in(0,1)); e=np.sqrt(np.convolve(e,np.ones(240)/240,'same')); return e[sr:-sr]
def one(a):
    n,k,ov=a; z=clip_seg(n).astype(float); x=np.stack([fftconvolve(z[:,c],H,'same') for c in(0,1)],1); x/=np.abs(x).max()
    T=M.integrated_loudness(x)+k; lo,hi=0,20
    for _ in range(9):
        m=(lo+hi)/2; y=run(x,sr,m,ov=ov)[0]
        if M.integrated_loudness(y.astype(float))<T: lo=m
        else: hi=m
    b=burst(y); r=np.sqrt((y.astype(float)**2).sum(1).mean()); return f'{n:10s} {"assim" if ov else "sim":5s} {T:.1f} LUFS, drive {m:.1f}: pior estalo {db(b.max()/r):.0f} dB, 99% {db(np.percentile(b,99)/r):.0f} dB'
if __name__=='__main__':
    k=float(sys.argv[2]) if len(sys.argv)>2 else 2
    with ProcessPoolExecutor(4) as ex:
        for r in ex.map(one,[(n,k,o) for n in NAMES for o in({},{18:1})]): print(r)
