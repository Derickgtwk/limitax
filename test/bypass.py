# bypass: identico a entrada, alinhado no tempo, inclusive com tudo ligado e em varios blocos
import sys,os;sys.path.insert(0,os.path.dirname(os.path.abspath(__file__)))
from lim import *
ok=True
def rep(n,c,m):
    global ok;ok&=bool(c);print('OK   ' if c else 'FALHA',n,m)
rng=np.random.default_rng(4)
for sr in(44100,48000,96000):
    x=rng.normal(0,.5,(sr,2)).astype(np.float32)
    for bl in(1,64,480,1000):
        y=run(x,sr,18,block=bl,ov={32:1,22:.8,23:1,24:1,18:1,31:-12})[0];rep(f'{sr} Hz, bloco {bl}: saida = entrada',np.array_equal(x,y),'')
print('TUDO OK' if ok else 'HOUVE FALHAS');sys.exit(not ok)
