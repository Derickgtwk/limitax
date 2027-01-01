# algoritmos: teto, latencia, blocos e troca com som sem estalo
import sys,os;sys.path.insert(0,os.path.dirname(os.path.abspath(__file__)))
from lim import *
ok=True
def rep(n,c,m):
    global ok;ok&=bool(c);print('OK   ' if c else 'FALHA',n,m,flush=True)
rng=np.random.default_rng(2);sr=48000;t=np.arange(2*sr)/sr
mus=(.5*np.sin(2*np.pi*60*t)+.3*np.sin(2*np.pi*700*t)*(t%.4<.2)+.6*rng.normal(0,.2,len(t))*(np.exp(-(t%.25)/.03)))
mus=np.stack([mus,np.roll(mus,300)],1)
for a in range(4):
    for s in(44100,48000,96000):
        w=-99
        for m in(0,1):
            for d in(6,24):
                y,l=run(mus,s,d,ov={33:a,18:m});w=max(w,tp(y)); rep(f'alg {a} {s} modo {m} +{d}: nada cortado',clamped()==0,clamped())
        rep(f'alg {a} {s}: teto',w<=-.95,'%.2f dBTP'%w)
    o=[run(mus,sr,12,block=b,ov={33:a,18:1})[0] for b in(1,64,1000)];rep(f'alg {a}: blocos iguais',all(np.array_equal(o[0],q) for q in o[1:]),'')
    rep(f'alg {a}: latencia',run(mus[:4800],sr,0,ov={33:a})[1]==run(mus[:4800],sr,0)[1],'')
x=.5*np.sin(2*np.pi*100*t)
for m in(0,1):
    for sw in(4800,9600,480):
        y=run(x,sr,12,block=480,ov={42:sw,18:m})[0][:,0].astype(float);S=np.abs(np.fft.rfft(y[4800:]*np.blackman(len(y)-4800)));f=np.fft.rfftfreq(len(y)-4800,1/sr)
        fixo=run(x,sr,12,ov={33:3,18:m})[0][:,0].astype(float);F=np.abs(np.fft.rfft(fixo[4800:]*np.blackman(len(y)-4800)))
        e=db(S[f>5000].max()/S.max());b=db(F[f>5000].max()/F.max());rep(f'troca a cada {sw}, modo {m}: sem estalo',e<max(-90,b+3),'%.0f dB (parado %.0f)'%(e,b))
        y=run(mus,sr,18,block=480,ov={42:sw,18:m})[0];rep(f'troca a cada {sw}, modo {m}: teto',tp(y)<=-.95 and clamped()==0,'%.2f'%tp(y))
print('TUDO OK' if ok else 'HOUVE FALHAS');sys.exit(not ok)
