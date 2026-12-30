# transformadores de entrada e saida
import sys,os,numpy as np; sys.path.insert(0,os.path.dirname(os.path.abspath(__file__)))
from lim import *
sr=48000;ok=True;t=np.arange(2*sr)/sr;rng=np.random.default_rng(3);ON={24:1}
def rep(n,c,m=''):
    global ok;ok&=bool(c);print('OK   ' if c else 'FALHA',n,m)
def h(y,f,k,s=sr): S=np.abs(np.fft.rfft(y[-s:,0].astype(float)*np.hanning(s)));return db(S[k*f-2:k*f+3].max()/S[f-2:f+3].max())
C=10**(-3/20);g=lambda f,k,A=C,s=sr,**o: h(run(A*np.sin(2*np.pi*f*np.arange(2*s)/s),s,ov={24:1,29:0,26:1}|{int(a[1:]):b for a,b in o.items()})[0],f,k,s)
v=[g(f,3) for f in(40,60,100,1000)];rep('o 3o nasce no grave e some nos medios',v[0]>v[1]>v[2]>v[3] and v[1]>-20 and v[3]<-60,'H3 em 40/60/100/1000 Hz: '+' '.join(f'{a:.0f}' for a in v)+' dB')
rep('transformador de saida tem 2o, o de entrada nao',g(60,2,_25=0)>-60 and g(60,2,_28=0)<-100,f'saida {g(60,2,_25=0):.0f} dB, entrada {g(60,2,_28=0):.0f} dB')
for s in(44100,96000): w=g(60,3,s=s);rep(f'igual em {s} Hz',abs(w-v[1])<.5,f'{w:.1f} dB')
x=.45*np.sin(2*np.pi*60*t)+.15*np.sin(2*np.pi*1000*t)
def im(k): S=np.abs(np.fft.rfft(run(x,ov={24:1,29:0,26:k})[0][-sr:,0].astype(float)*np.blackman(sr)));return db(max(S[1000+q-2:1000+q+3].max() for q in(-120,-60,60,120))/S[1000])
rep('grave nao embola o medio no Alem',im(1)<-50 and im(0)<-25,f'bandas laterais: RCA {im(0):.0f} dB, Alem {im(1):.0f} dB')
r=[]
for f in(30,1000,15000): S=[np.abs(np.fft.rfft(run(.05*np.sin(2*np.pi*f*t),ov=o)[0][-sr:,0].astype(float)))[f] for o in({},{24:1,25:0,28:0})];r.append(db(S[1]/S[0]))
rep('resposta dentro do manual (+-1,5 dB, 30 Hz a 15 kHz)',max(map(abs,r))<1.6,' '.join(f'{a:+.1f}' for a in r)+' dB')
def cases(s):
    u=np.arange(2*s)/s;return {'ruido':rng.normal(0,.3,(2*s,2)),'808':np.sin(2*np.pi*45*u)*np.exp(-3*(u%.5)),'quadrada 40 Hz':.5*np.sign(np.sin(2*np.pi*40*u)),'seno 20 Hz':np.sin(2*np.pi*20*u)}
for s in(44100,48000,96000):
    for m in(0,1):
        r={n:(tp(run(z,s,drive=12,ov={24:1,18:m,26:s==48000})[0]),clamped()) for n,z in cases(s).items()};rep(f'teto, {s} Hz, modo {m}',max(a for a,_ in r.values())<=-.6 and max(b for _,b in r.values())==0,' '.join(f'{n} {a:.2f}' for n,(a,_) in r.items()))
z=rng.normal(0,.2,(sr,2));a=run(z,drive=6,ov=ON)[0];rep('tamanho do bloco',all(np.array_equal(a,run(z,drive=6,block=b,ov=ON)[0]) for b in(1,64,333)))
b=z.copy();b[100]=np.nan;b[200]=np.inf;b[300]=1e30;b[400:900]=-1e4;y=run(b,drive=24,ov=ON)[0];rep('entradas absurdas',np.isfinite(y).all() and np.sqrt((y[sr//2:]**2).mean())>.01)
q=np.zeros((5*sr,2));q[:sr]=z;y=run(q,ov=ON)[0];rep('silencio depois',np.abs(y[4*sr:]).max()<1e-5,f'{np.abs(y[4*sr:]).max():.1e}')
print('TUDO OK' if ok else 'HOUVE FALHAS');sys.exit(not ok)
