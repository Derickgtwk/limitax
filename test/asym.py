# modo assimetrico: independencia dos semiciclos, passagem por zero, DC, pico real
import sys,numpy as np; sys.path.insert(0,__file__.rsplit('/',1)[0])
from lim import *
sr=48000;t=np.arange(3*sr)/sr;ok=True;rng=np.random.default_rng(1)
def rep(n,c,m):
    global ok;ok&=bool(c);print('OK   ' if c else 'FALHA',n,m)
A={18:1}
def harm(y,f,k): y=y[-sr:,0].astype(float);S=np.abs(np.fft.rfft(y*np.blackman(sr)));return [db(S[f*i-3:f*i+4].max()/S[f-3:f+4].max()) for i in k]
def al(y,f):
    y=y[-sr:,0].astype(float);S=np.abs(np.fft.rfft(y*np.blackman(sr)));m=np.ones(len(S),bool);m[:8]=0
    for i in range(1,int(24000//f)+1): m[max(0,i*f-6):i*f+7]=0
    return db(np.sqrt((S[m]**2).sum())/S[f-3:f+4].max())
for f in(50,400,3000):
    x=np.sin(2*np.pi*f*t);a=run(x,drive=8,ov=A)[0];b=run(x,drive=8)[0]; h=harm(a,f,range(2,8)); rep(f'seno simetrico {f} Hz',max(h)<-60,f'pior harmonico {max(h):.0f} dB; dif p/ modo simetrico {np.abs(a-b)[sr:].max():.1e}')
pulse=lambda f,n=8:sum(np.cos(2*np.pi*f*k*t) for k in range(1,n+1))
P=pulse(150);P=P/np.abs(P).max(); rep('onda de teste',1,f'pico +{P.max():.2f} / {P.min():.2f}')
for f in (150,997):
    x=pulse(f);x=x/np.abs(x).max()
    for d in(6,12):
        a=run(x,drive=d,ov=A)[0];b=run(x,drive=d)[0];s=a[sr:];r=lambda z:np.sqrt((z[sr:]**2).mean())
        rep(f'pulsos {f} Hz +{d}',tp(a)<=-.8 and abs(s.mean())<.01,f'picos +{s.max():.3f}/{s.min():.3f} (simetrico +{b[sr:].max():.3f}/{b[sr:].min():.3f}) DC {s.mean():+.4f} RMS {db(r(a)/r(b)):+.1f} dB pico real {tp(a):.2f}')
# zero: harmonicos altos com e sem a sobreposicao, mesmo sinal
x=np.sin(2*np.pi*997*t);x=np.where(x>0,x,.5*x); x-=x.mean()
u=np.sin(2*np.pi*400*t)+.45*np.cos(2*np.pi*800*t)
for ovl in(1e-5,.1,.2,.35,.5,1):
    y=run(u,drive=9,ov={18:1,19:ovl})[0];h=harm(y,400,range(9,40)); s=y[sr:]; print(f'  sobreposicao {ovl:<6} harmonicos 9 a 39: pior {max(h):.0f} dB, soma {10*np.log10(sum(10**(v/10) for v in h)):.0f} dB | aliasing {al(y,400):.0f} dB | picos +{s.max():.3f}/{s.min():.3f} RMS {db(np.sqrt((s**2).mean())):.2f}')
for n,z in {'ruido':rng.normal(0,.3,(sr,2)),'ruido enviesado':np.maximum(rng.normal(0,.4,(sr,2)),-.15),'impulsos':(rng.random((sr,2))<.002)*rng.choice([-1,1],(sr,2)),'quadrada 30%':np.repeat(np.where((t[:sr]*313)%1<.3,1,-.43)[:,None],2,1)}.items():
    for s in(44100,48000,96000):
      if s==96000: from scipy.signal import firwin,fftconvolve
      if s==96000: z=fftconvolve(z,firwin(127,20000,fs=s)[:,None],'same',axes=0)
      y=run(z,sr=s,drive=18,ov=A)[0];rep(f'{n} {s}',tp(y)<=-.75,f'pico real {tp(y):.2f} dBTP, DC {y.mean():+.4f} (entrada {z.mean():+.3f})')
z=rng.normal(.02,.3,(sr,2));a=run(z,drive=10,block=512,ov=A)[0];rep('tamanho do bloco',all(np.array_equal(a,run(z,drive=10,block=b,ov=A)[0]) for b in(1,64,333)),'identico')
q=np.zeros((6*sr,2));q[:sr]=np.abs(z);y=run(q,drive=12,ov=A)[0];rep('silencio depois',np.abs(y[5*sr:]).max()<1e-6,f'{np.abs(y[5*sr:]).max():.1e}')
x=rng.normal(0,.05,(sr,2)).astype(np.float32);rep('transparente',np.abs(run(x,ov=A)[0]-x).max()<1e-7,'')
b=z.copy();b[100]=np.nan;b[200]=np.inf;b[300]=1e30;y=run(b,drive=24,ov=A)[0];rep('NaN/Inf',np.isfinite(y).all() and np.abs(y).max()<=.8914,'')
print('TUDO OK' if ok else 'HOUVE FALHAS');sys.exit(not ok)
