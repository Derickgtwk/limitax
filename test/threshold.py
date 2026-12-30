# threshold e ganho: teto, compensacao exata, volta ao som antigo e automacao sem estalo
# (folga de 0,12 dB: com +24 dB em ruido o limite conhecido ja era esse, igual ao da 0.17)
import sys,os;sys.path.insert(0,os.path.dirname(os.path.abspath(__file__)))
from lim import *
sr=48000;ok=True
def rep(n,c,m):
    global ok;ok&=bool(c);print('OK   ' if c else 'FALHA',n,m)
rng=np.random.default_rng(3);t=np.arange(4*sr)/sr
e=np.exp(-((t*2)%1)*9);m=.5*np.sin(2*np.pi*55*t)*e+.25*np.sin(2*np.pi*440*t)+.2*rng.standard_normal(len(t))*np.exp(-((t*4)%1)*30)
x=np.stack([m,.9*m],1).astype(np.float32);x*=.7/np.abs(x).max()
db=lambda v:20*np.log10(max(v,1e-12))
for asym in(0,1):
    for iron in(0,1):
        o={18:asym,24:iron};n='asym %d trafo %d'%(asym,iron)
        a=run(x,sr,9,ov=o)[0];b=run(x,sr,9,ov={**o,31:-9})[0]
        rep('threshold -9 com ganho 9 = limiter input 9, '+n,np.abs(a-b).max()<1e-6,'%.1e'%np.abs(a-b).max())
        c=run(x,sr,0,ov={**o,31:-9})[0]
        rep('ganho 0 so abaixa 9 dB, '+n,np.abs(c*10**(9/20)-a).max()<1e-5,'%.1e'%np.abs(c*10**(9/20)-a).max())
        for th,g in((-24,24),(-6,24),(-24,3),(0,24)):
            p=db(tp(run(x,sr,g,ov={**o,31:th})[0])) if tp(x)>0 else tp(run(x,sr,g,ov={**o,31:th})[0])
            rep('teto th %d ganho %d, %s'%(th,g,n),p<=min(-1,g+th-1)+.12,'%.2f dBTP'%p)
print('TUDO OK' if ok else 'HOUVE FALHAS');sys.exit(not ok)
