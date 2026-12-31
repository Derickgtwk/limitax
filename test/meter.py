# medidor de saturacao: bate com a FFT, le zero sem saturacao, nao mexe no som
import sys,os,ctypes as C,numpy as np; sys.path.insert(0,os.path.dirname(os.path.abspath(__file__)))
from lim import *
from lim import _l
_l.satmeter.restype=C.c_double
sr=48000;ok=True;t=np.arange(2*sr)/sr
def rep(n,c,m=''):
    global ok;ok&=bool(c);print('OK   ' if c else 'FALHA',n,m)
def both(a,k,amp=.4):
    y=run(amp*np.sin(2*np.pi*1000*t),ov={22:a,26:k,23:.5})[0];m=_l.satmeter()
    S=np.abs(np.fft.rfft(y[-sr:,0].astype(float)*np.hanning(sr)));S[:990]=0;T=(S**2).sum();p=(S[998:1003]**2).sum();return m,100*np.sqrt((T-p)/T)
for k,n in((0,'RCA'),(1,'Alem')):
    r=[both(a,k) for a in(.2,.5,.8,1)];rep(f'{n}: medidor contra FFT, 1 kHz',all(abs(m-f)<.05*f+.02 for m,f in r),' '.join(f'{m:.2f}/{f:.2f}%' for m,f in r))
z=np.random.default_rng(1).normal(0,.15,(2*sr,2));run(z,drive=8,ov={24:0});rep('tudo desligado le zero',_l.satmeter()<1e-6,f'{_l.satmeter():.1e}%')
run(.4*np.sin(2*np.pi*60*t),ov={24:1});rep('transformador sozinho aparece no grave',_l.satmeter()>3,f'{_l.satmeter():.1f}%')
def low(f,a):
    y=run(a*np.sin(2*np.pi*f*t),ov={24:1,26:1,25:0})[0];m=_l.satmeter();S=np.abs(np.fft.rfft(y[-sr:,0].astype(float)*np.blackman(sr)));h=[S[f*k-2:f*k+3].max() for k in range(1,12)];return m,100*np.sqrt(sum(v*v for v in h[1:]))/h[0]
r=[low(f,a) for f,a in((50,.03),(50,.05),(50,.4),(100,.1))];rep('transformador de saida contra FFT, grave baixo e forte',all(abs(m-q)<.08*q+.05 for m,q in r),' '.join(f'{m:.2f}/{q:.2f}%' for m,q in r))
run(np.zeros((sr,2)),ov={22:1,24:1});rep('silencio le zero e finito',np.isfinite(_l.satmeter()) and _l.satmeter()<.1,f'{_l.satmeter():.1e}%')
_l.satmeter_ch.restype=C.c_double
m=.4*np.sin(2*np.pi*1000*t);run(np.stack([m,m*.05],1),ov={22:.6,26:0});a,b=_l.satmeter_ch(0),_l.satmeter_ch(1);rep('cada canal tem a sua leitura',a>5*b and b>0,f'esquerdo {a:.2f}%, direito 26 dB mais baixo {b:.2f}%')
print('TUDO OK' if ok else 'HOUVE FALHAS');sys.exit(not ok)
