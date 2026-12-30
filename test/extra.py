# 1) buraco depois de um transiente  2) recuperacao depois de limitacao longa  3) IMD
import sys,numpy as np; sys.path.insert(0,'test')
from lim import *
sr=48000;t=np.arange(4*sr)/sr
def rec(e,a,db_=1.):
    i=np.where(e[a:]<db_)[0]; return 1000*i[0]/sr if len(i) else -1
pad=.3*np.sin(2*np.pi*440*t)
x=pad.copy(); a=sr; x[a:a+96]+=.9*2*np.hanning(96)      # estalo de 2 ms, +~5 dB acima do teto
for f,nm in((8000,'agudo'),(60,'grave')):
    z=pad*0; n=int((.004 if f>1000 else .2)*sr); z[a:a+n]=2.2*np.sin(2*np.pi*f*t[:n]); X=(pad+z).astype(np.float32); X=np.stack([X,X],1)
    _,_,g,_=run(X,trace=True); print(nm,'curto: reducao max %.1f dB, volta a 1 dB em %.0f ms'%(g.max(),rec(g,a+n)),'| conv200 max %.1f, %.0f ms'%(lambda e:(e.max(),rec(e,a+n)))(conventional(X,sr,0,200)[1]))
z=pad*0; z[:2*sr]=1.78*np.sin(2*np.pi*300*t[:2*sr]); _,_,g,_=run(np.stack([z,z],1),trace=True); print('sustentado 2 s: reducao %.1f dB, volta a 3 dB em %.0f ms, 1 dB em %.0f ms'%(g[2*sr-10],rec(g,2*sr,3),rec(g,2*sr,1)))
def imd(y,f1,f2):
    y=y[-sr:,0].astype(float);S=np.abs(np.fft.rfft(y*np.blackman(sr)));p=S[f2-4:f2+5].max();return db(max(S[f2+s*k*f1-3:f2+s*k*f1+4].max() for s in(1,-1) for k in(1,2,3))/p)
u=(.75*np.sin(2*np.pi*60*t)+.19*np.sin(2*np.pi*7000*t)).astype(np.float32);U=np.stack([u,u],1)
for d in(6,12): print('IMD 60+7000 Hz +%d dB: novo %.0f dB, conv50 %.0f, conv200 %.0f'%(d,imd(run(U,drive=d)[0],60,7000),imd(conventional(U,sr,d,50)[0],60,7000),imd(conventional(U,sr,d,200)[0],60,7000)))
