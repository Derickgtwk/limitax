# saturacao por algoritmo: RCA (contra os circuitos simulados em ngspice) e Alem
import sys,os,json,ctypes as C,numpy as np; sys.path.insert(0,os.path.dirname(os.path.abspath(__file__)))
from lim import *
from lim import _l; satrun=_l.satrun
sr=48000;ok=True;t=np.arange(2*sr)/sr;rng=np.random.default_rng(1);LOW=10**(-12/20) # sinal baixo o bastante para o limiter ficar parado
def rep(n,c,m=''):
    global ok;ok&=bool(c);print('OK   ' if c else 'FALHA',n,m)
def spec(y): return np.abs(np.fft.rfft(y[-sr:,0].astype(float)*np.blackman(sr)))
def H(y,f,n=3): S=spec(y);g=[S[k*f-3:k*f+4].max() for k in range(1,n+1)];return [100*v/g[0] for v in g[1:]]
def im(parts,a,k,q=0):
    S=spec(run(sum(A*np.sin(2*np.pi*f*t+i) for i,(f,A) in enumerate(parts)),ov={22:a,26:k,23:1})[0])**2;T=S.sum();S[:3]=0
    for f,_ in parts:
        for q in range(1,23990//f+1): S[f*q-4:f*q+5]=0
    return 10*np.log10(S.sum()/T)
# --- RCA contra os circuitos simulados em ngspice. Niveis em dB: 0 = 50 mV de pico na entrada.
REF=json.load(open(os.path.join(os.path.dirname(os.path.abspath(__file__)),'ref_rca.json')));BITE={'jfet':0,'valv':1}
def sat(x,a,kind=0,bite=0.,iron=0.): # ferro desligado: a simulacao usa trafos ideais
    L=np.ascontiguousarray(x).astype(np.float32);p,q=np.zeros_like(L),np.zeros_like(L);P=lambda v:v.ctypes.data_as(C.c_void_p)
    satrun(P(L),P(L),P(p),P(q),C.c_long(len(L)),C.c_double(sr),C.c_double(a),kind,C.c_double(bite),C.c_double(iron));return p.astype(float)
def split(d): # nivel d = controle (ate +12 dB) + sinal
    k=max(d,-12);r=np.roots([-24,60,-24-k]);return float(min(r.real)),10**((d-k)/20)
def h23(y,f): S=np.abs(np.fft.rfft(y));n=round(f*len(y)/sr);return [20*np.log10(S[n*k]/S[n]+1e-9) for k in(2,3)]
E={}
for c,f,d,h2,h3 in REF['regime']:
    a,g=split(d);r=h23(sat(g*np.sin(2*np.pi*f*t),a,0,BITE[c])[-sr:],f);E.setdefault((c,f),[]).append((r[0]-h2,r[1]-h3 if h3>-60 else np.nan))
for (c,f),v in E.items():
    v=np.array(v);m=np.sqrt(np.nanmean(v**2,0));w=np.nanmax(abs(v),0)
    # valvula em 50 Hz: o circuito perde ~2 dB de grave, o algoritmo devolve; por isso a proporcao difere mais
    rep(f'RCA x circuito, {c}, {f} Hz, -24 a +12 dB',m.max()<(2.5 if (c,f)==('valv',50) else 1.6) and w.max()<4.5,f'erro H2 medio {m[0]:.1f} max {w[0]:.1f} | H3 medio {m[1]:.1f} max {w[1]:.1f} dB')
for r in REF['entrada']:
    c,d=r[:2];x=np.sin(2*np.pi*1000*t)*(t>=.02);y=sat(x,split(d)[0],0,BITE[c]);got=[]
    for ms in(10,50,260): n=48*(ms+20)+32;got+=h23(y[n:n+480],1000)
    e=np.abs(np.array(got)-r[2:]);rep(f'entrada do som, {c}, {d:+d} dB',e.max()<4,'H2/H3 em 10, 50 e 260 ms: '+' '.join(f'{a:.0f}({b:.0f})' for a,b in zip(got,r[2:])))
for r in REF['dois_tons']:
    c,d=r[:2];a,g=split(d);S=np.abs(np.fft.rfft(sat(g*(.77*np.sin(2*np.pi*60*t)+.23*np.sin(2*np.pi*1000*t)),a,0,BITE[c])[-sr:]))
    got=[20*np.log10(S[f]/S[1000]) for f in(940,1060,880,1120)];rep(f'grave + medio, {c}, {d:+d} dB',np.abs(np.array(got)-r[2:]).max()<4,' '.join(f'{a:.0f}({b:.0f})' for a,b in zip(got,r[2:])))
v=[h23(sat(np.sin(2*np.pi*1000*t),split(6)[0],0,b)[-sr:],1000)[1] for b in np.linspace(0,1,6)];rep('Mordida do RCA cresce sem salto',np.all(np.diff(v)>0),'H3 em +6 dB: '+' '.join(f'{x:.0f}' for x in v))
def on(f,b): # 3 harmonicos na entrada (30 a 90 ms) e na nota sustentada
    y=sat(.5*np.sin(2*np.pi*f*t)*(t>=.2),.6,1,b);r=[]
    for a in(.23,1.4):
        n=2880;S=np.abs(np.fft.rfft(y[int(a*sr):int(a*sr)+n]*np.hanning(n)));k=f*n//sr;g=[S[k*m-2:k*m+3].max() for m in(1,2,3)];r+=[db(g[1]/g[0]),db(g[2]/g[0])]
    return r
for f in(100,500,2000):
    a,b=on(f,0),on(f,1);rep(f'Mordida do Alem, {f} Hz: 3o sobe no ataque e relaxa, 2o fica',b[1]>a[1]+8 and b[1]>b[3]+5 and abs(b[0]-a[0])<3,'2o %.0f -> %.0f, 3o %.0f -> %.0f no ataque e %.0f sustentado'%(a[0],b[0],a[1],b[1],b[3]))
z0=rng.normal(0,.1,6*sr)
for k,b in((0,0),(0,1),(1,0),(1,1)):
    y=sat(z0,.9,k,b)[3*sr:];hp=lambda v:np.diff(v);rep(f'volume compensado, tipo {k}, mordida {b}',abs(db(y.std()/z0[3*sr:].std()))<.4,f'{db(y.std()/z0[3*sr:].std()):+.2f} dB')
BM=[(61,.4),(1013,.12)];MX=[(59,.3),(223,.1),(337,.1),(1103,.07),(3001,.04)]
for n,P in(('grave + medio',BM),('mistura',MX)):
    r,b,c=im(P,.5,0),im(P,.5,1),im(P,.5,1,1);rep(f'intermodulacao, {n}, 50%',b<r-10 and c<r,f'RCA {r:.0f} dB, Alem {b:.0f} dB, Alem com Mordida {c:.0f} dB')
for k,q0 in((0,0),(0,1),(1,0),(1,1)):
    for f in(1501,4001,9001,15001):
        S=spec(run(.7*np.sin(2*np.pi*f*t),ov={22:1,26:k,23:q0})[0]);p=S.max();S[:20]=0;S[20000:]=0
        for q in range(1,20000//f+1): S[q*f-6:q*f+7]=0
        rep(f'aliasing, tipo {k}, mordida {q0}, 100%, {f} Hz',db(S.max()/p)<-60,f'{db(S.max()/p):.0f} dB')
z=rng.normal(0,.3,(sr,2))
for k in(0,1):
    for m in(0,1):
        for s in(44100,48000,96000): y=run(z,sr=s,drive=18,ov={22:1,18:m,26:k,23:1})[0];rep(f'pico real, tipo {k}, modo {m}, {s}',tp(y)<=(-.65 if m else -.75) and np.isfinite(y).all(),f'{tp(y):.2f} dBTP, cortes {clamped()}')
    a=run(z,drive=6,ov={22:.6,26:k,23:1})[0];rep('tamanho do bloco',all(np.array_equal(a,run(z,drive=6,block=b,ov={22:.6,26:k,23:1})[0]) for b in(1,64,333)))
    b=z.copy();b[100]=np.nan;b[200]=np.inf;b[300]=1e30;b[400:900]=-1e4;y=run(b,drive=24,ov={22:1,26:k,23:1})[0];rep('entradas absurdas',np.isfinite(y).all() and np.sqrt((y[sr//2:]**2).mean())>.01)
    q=np.zeros((6*sr,2));q[:sr]=z;y=run(q,ov={22:1,26:k,23:1})[0];rep('silencio depois',np.abs(y[5*sr:]).max()<1e-5,f'{np.abs(y[5*sr:]).max():.1e}')
    rep('Off nao muda nada',np.array_equal(run(z,drive=6,ov={26:k})[0],run(z,drive=6)[0]))
print('TUDO OK' if ok else 'HOUVE FALHAS');sys.exit(not ok)
