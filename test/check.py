import sys,numpy as np; sys.path.insert(0,__file__.rsplit('/',1)[0])
from lim import *
sr=48000; ok=True
def rep(name,cond,msg):
    global ok; ok&=bool(cond); print(('OK   ' if cond else 'FALHA'),name,msg)
rng=np.random.default_rng(1)
def spec(y,f,n=48000):
    y=y[-n:,0].astype(float); S=np.abs(np.fft.rfft(y*np.blackman(n)))/n; return S
def thd(y,f):
    S=spec(y,f); g=lambda k:np.sqrt((S[k-4:k+5]**2).sum()); h=np.sqrt(sum(g(k*f)**2 for k in range(2,int(23000//f)))); a=g(f)
    m=np.ones(len(S),bool); 
    for k in range(1,int(24000//f)): m[max(0,k*f-6):k*f+7]=False
    m[:8]=False
    return 100*h/a, db(np.sqrt((S[m]**2).sum())/a)
# transparencia
x=rng.normal(0,.05,(sr,2)).astype(np.float32); y,lat=run(x); rep('transparente abaixo do teto',np.abs(y-x).max()<1e-7,f'dif max {np.abs(y-x).max():.1e}, latencia {lat} amostras')
i=np.zeros((4800,2)); i[1000]=.5; y,_=run(i); rep('latencia informada',np.argmax(np.abs(y[:,0]))==1000,'impulso alinhado')
t=np.arange(3*sr)/sr
for f in (40,60,100,400,1000,5000):
    r=[]
    for d in (3,6,12):
        y,_=run(np.sin(2*np.pi*f*t)*10**(-1/20),drive=d); r.append(thd(y,f)+(tp(y[sr:]),))
    rep(f'seno {f} Hz THD',max(a[0] for a in r)<.1 and max(a[2] for a in r)<=-.95,' '.join(f'{a[0]:.4f}%/nao-harm {a[1]:.0f}dB/pico {a[2]:.2f}' for a in r))
sw=np.sin(2*np.pi*50*2/np.log(400)*(np.exp(t/3*np.log(400))-1))
y,_=run(sw,drive=12); rep('varredura +12 dB',tp(y)<=-.9,f'pico real {tp(y):.2f} dBTP')
for name,z in {'ruido':rng.normal(0,.3,(sr,2)),'impulsos':(rng.random((sr,2))<.002)*rng.choice([-1,1],(sr,2)),'quadrada':np.sign(np.sin(2*np.pi*997*t))[:sr]}.items():
    for s in (44100,48000,96000,192000):
        y,_=run(z,sr=s,drive=18); rep(f'{name} {s}',tp(y)<=-.8 and np.abs(y).max()<=10**(-1/20)+1e-6,f'pico real {tp(y):.2f} dBTP')
z=rng.normal(0,.3,(sr,2)); a=run(z,drive=10,block=512)[0]
rep('tamanho do bloco',all(np.array_equal(a,run(z,drive=10,block=b)[0]) for b in(1,64,333)),'identico em 1/64/333/512')
q=np.zeros((4*sr,2)); q[:sr]=z; y,_,g,_=run(q,drive=12,trace=True); rep('silencio depois do sinal',np.abs(y[sr+4800:]).max()==0,'saida zero')
b=z.copy(); b[100]=np.nan; b[200]=np.inf; b[300]=1e30; y,_=run(b,drive=24); rep('NaN/Inf na entrada',np.isfinite(y).all() and np.abs(y).max()<=.8914,'saida finita')
y,_=run(np.full((sr,2),.9),drive=6); rep('DC',np.isfinite(y).all(),'ok')
from crackle import sigs,splat
for m in (0,1):
    for n,s in sigs().items():
        r=[]
        for d in (3,12): y,_=run(s,drive=d,ov={18:m}); a,b=splat(y[:,0].astype(float),s); r.append(a-b); cl=clamped()
        rep(f'sem estalo, {"assimetrico" if m else "simetrico"}, {n}',max(r)<8 and cl==0,'sujeira acima de 2 kHz sobe %.1f dB (+3) e %.1f dB (+12) sobre a entrada'%tuple(r))
print('TUDO OK' if ok else 'HOUVE FALHAS'); sys.exit(not ok)
