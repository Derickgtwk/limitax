# ferro: transformador do preamp (tipo RCA) e botao de saida
import sys,os,numpy as np; sys.path.insert(0,os.path.dirname(os.path.abspath(__file__)))
from lim import *
sr=48000;ok=True;t=np.arange(2*sr)/sr;rng=np.random.default_rng(3);ON={24:1};DRY={24:1,29:0} # DRY: so os harmonicos, sem a parte linear
def rep(n,c,m=''):
    global ok;ok&=bool(c);print('OK   ' if c else 'FALHA',n,m)
def h(y,f,k,s=sr): S=np.abs(np.fft.rfft(y[-s:,0].astype(float)*np.hanning(s)));return db(S[k*f-2:k*f+3].max()/S[f-2:f+3].max())
C=10**(-1/20)
v=[h(run(C*np.sin(2*np.pi*f*t),ov=DRY)[0],f,3) for f in(25,50,100,1000)]
rep('o 3o nasce no grave e some nos medios',abs(v[1]+23.4)<1.5 and v[0]>v[1]+7 and v[2]<v[1]-15 and v[3]<-90,'H3 em 25/50/100/1000 Hz: '+' '.join(f'{a:.0f}' for a in v)+' dB')
d=h(run(C*np.sin(2*np.pi*50*t),ov=DRY)[0],50,3)-h(run(C/2*np.sin(2*np.pi*50*t),ov=DRY)[0],50,3);rep('cresce como ferro (x4 a x5 em 6 dB)',11<d<14.5,f'{d:.1f} dB')
for s in(44100,96000):
    u=np.arange(2*s)/s;w=h(run(C*np.sin(2*np.pi*50*u),s,ov=DRY)[0],50,3,s);rep(f'igual em {s} Hz',abs(w-v[1])<.3,f'{w:.1f} dB')
x=.55*np.sin(2*np.pi*50*t)+.15*np.sin(2*np.pi*1000*t);S=np.abs(np.fft.rfft(run(x,ov=DRY)[0][-sr:,0].astype(float)*np.blackman(sr)));sb=max(S[1000+k-2:1000+k+3].max() for k in(-100,-50,50,100));rep('medio limpo sob grave forte',db(sb/S[1000])<-45,f'bandas laterais {db(sb/S[1000]):.0f} dB')
def cases(s):
    u=np.arange(2*s)/s;return {'ruido':rng.normal(0,.3,(2*s,2)),'808':np.sin(2*np.pi*45*u)*np.exp(-3*(u%.5)),'quadrada 40 Hz':.5*np.sign(np.sin(2*np.pi*40*u)),'seno 20 Hz':np.sin(2*np.pi*20*u)}
for s in(44100,48000,96000):
    for m in(0,1):
        r={n:(tp(run(z,s,drive=12,ov={24:1,18:m})[0]),clamped()) for n,z in cases(s).items()};rep(f'teto, {s} Hz, modo {m}',max(a for a,_ in r.values())<=-.6 and max(b for _,b in r.values())==0,' '.join(f'{n} {a:.2f}' for n,(a,_) in r.items()))
z=rng.normal(0,.2,(sr,2));a=run(z,drive=6,ov=ON)[0];rep('tamanho do bloco',all(np.array_equal(a,run(z,drive=6,block=b,ov=ON)[0]) for b in(1,64,333)))
b=z.copy();b[100]=np.nan;b[200]=np.inf;b[300]=1e30;b[400:900]=-1e4;y=run(b,drive=24,ov=ON)[0];rep('entradas absurdas',np.isfinite(y).all() and np.sqrt((y[sr//2:]**2).mean())>.01)
q=np.zeros((5*sr,2));q[:sr]=z;y=run(q,ov=ON)[0];rep('silencio depois',np.abs(y[4*sr:]).max()<1e-5,f'{np.abs(y[4*sr:]).max():.1e}')
for f in(30,50,100):
    r=[]
    for i in(0,.10): y=run(.5*np.sin(2*np.pi*f*t),ov={22:.75,26:0,23:1,25:i})[0];S=np.abs(np.fft.rfft(y[-sr:,0].astype(float)));r+=[h(y,f,3),db(S[f])]
    rep(f'ferro do preamp, {f} Hz, 75%, valvula',np.isfinite(r).all(),f'H3 {r[0]:.1f} -> {r[2]:.1f} dB, nivel {r[3]-r[1]:+.2f} dB')
print('TUDO OK' if ok else 'HOUVE FALHAS');sys.exit(not ok)
