# Procura o "som rachando": o que o limiter acrescenta que nao e so mudanca de volume.
# Sinais sem agudo nenhum: tudo que sair acima de 1 kHz (ou longe das notas) foi criado pelo limiter.
import sys,os,numpy as np; sys.path.insert(0,os.path.dirname(os.path.abspath(__file__)))
from lim import *
from scipy.signal import butter,sosfiltfilt
sr=48000
def sigs():
    t=np.arange(4*sr)/sr; tt=t%.5; S={}
    S['808']=np.sin(2*np.pi*(48*tt+3*(1-np.exp(-tt*35))))*np.exp(-tt*5)*np.minimum(1,tt/.003)
    S['bumbo curto']=np.sin(2*np.pi*(52*tt+6*(1-np.exp(-tt*45))))*np.exp(-tt*16)*np.minimum(1,tt/.002)
    o=sum(np.sin(2*np.pi*f*k*t+k*k)/k for f in(110,164.8,220,277.2) for k in(1,2)); S['acorde de orgao']=o*np.minimum(1,(t%1)/.004)*np.minimum(1,(1-t%1)/.01)
    p=sum(np.sin(2*np.pi*f*t) for f in(196,247,294,370)); S['piano eletrico']=p*np.exp(-(t%.7)*6)*np.minimum(1,(t%.7)/.0025)
    return {k:v/np.abs(v).max() for k,v in S.items()}
HP=butter(6,2000,'high',fs=sr,output='sos')
def splat(y,x):   # pior trecho de 5 ms acima de 2 kHz, em dB relativo ao pico do sinal; desconta o que ja havia
    h=lambda z:np.sqrt(np.convolve(sosfiltfilt(HP,z)**2,np.ones(240)/240,'same'))
    d=h(y)[sr//2:-sr//4]; return db(d.max()/np.abs(y).max()), db(h(x)[sr//2:-sr//4].max()/np.abs(x).max())
if __name__=='__main__':
    for n,x in sigs().items():
        for d in (0,3,6,12):
            y,_=run(x,sr,d); s,s0=splat(y[:,0].astype(float),x); print(f'{n:16s} +{d:<2} sujeira acima de 2 kHz {s:6.1f} dB (entrada {s0:6.1f})')
