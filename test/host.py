# carrega o VST3 pronto num host (pedalboard) e compara com o nucleo testado
import sys,numpy as np; sys.path.insert(0,__file__.rsplit('/',1)[0])
from lim import *; from pedalboard import load_plugin
p=load_plugin(sys.argv[1]); print({k:str(v) for k,v in p.parameters.items()}); p.drive_db=9.
z=np.random.default_rng(0).normal(0,.3,(96000,2)).astype(np.float32)
y=p.process(z.T,48000,buffer_size=512,reset=True).T; r,_=run(z,drive=float(p.drive_db))
print('latencia no host',getattr(p,'reported_latency_samples',None)); k=min(len(y),len(r))
print('dif max VST3 x nucleo (regime)',np.abs(y[4800:k]-r[4800:k]).max())

p2=load_plugin(sys.argv[1]); print([k for k in p2.parameters if 'mode' in k]); p2.drive_db=9.; setattr(p2,[k for k in p2.parameters if 'mode' in k][0],p2.parameters['mode'].valid_values[1] if hasattr(p2.parameters['mode'],'valid_values') and p2.parameters['mode'].valid_values else True)
y=p2.process(z.T,48000,buffer_size=512,reset=True).T; r,_=run(z,drive=float(p2.drive_db),ov={18:1}); k=min(len(y),len(r)); print('assimetrico: dif max VST3 x nucleo',np.abs(y[4800:k]-r[4800:k]).max())
t=np.arange(48000)/48000; x=(np.sin(2*np.pi*100*t)+.5*np.cos(2*np.pi*200*t)).astype(np.float32); X=np.stack([x,x]); out=[]
for i,v in enumerate([0,1,0,1]):
    p2.parameters['mode'].raw_value=v; out.append(p2.process(X,48000,buffer_size=512,reset=False))
o=np.concatenate([a[0] for a in out if a.size]); d=np.abs(np.diff(o)); print('troca de modo: maior salto',d[9600:].max(),'maior salto sem troca',d[24000:44000].max())
