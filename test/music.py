import sys,os,glob,numpy as np,soundfile as sf; sys.path.insert(0,__file__.rsplit('/',1)[0])
from lim import *; import pyloudnorm as pyln
from scipy.signal import hilbert,butter,sosfiltfilt
from concurrent.futures import ProcessPoolExecutor
sr=48000; M=pyln.Meter(sr); A=sys.argv[1]  # pasta com WAVs estereo em 48 kHz, 20 s ou mais
NAMES=sorted(os.path.splitext(os.path.basename(f))[0] for f in glob.glob(A+'/*.wav'))
def sdr(x,y,n=2048):
    k=len(x)//n; X=x[:k*n].reshape(k,-1).astype(float);Y=y[:k*n].reshape(k,-1).astype(float)
    w=np.repeat(np.hanning(n),2); X=X*w;Y=Y*w; g=(X*Y).sum(1)/((X*X).sum(1)+1e-12); E=((Y-g[:,None]*X)**2).sum(1); P=(Y**2).sum(1); m=P>P.max()*1e-4
    return float(np.median(10*np.log10(P[m]/(E[m]+1e-15)))), float(np.percentile(10*np.log10(P[m]/(E[m]+1e-15)),5))
def clip_seg(name):
    x,_=sf.read(f'{A}/{name}.wav',dtype='float32'); L=20*sr
    i=max(range(0,len(x)-L,5*sr),key=lambda i:np.mean(x[i:i+L]**2)); return x[i:i+L]
def kickpad():
    t=np.arange(6*sr)/sr; tt=t%.5; k=.9*np.sin(2*np.pi*(50*tt+4*(1-np.exp(-tt*30))))*np.exp(-tt*9); return (k+.12*np.sin(2*np.pi*1500*t)).astype(np.float32),t
def padmod(y):
    s=butter(4,[1300,1700],'band',fs=sr,output='sos'); e=db(np.abs(hilbert(sosfiltfilt(s,y[:,0].astype(float)))))[2*sr:-sr]; return float(np.percentile(e,98)-np.percentile(e,2))
SEG={}
def job(a):
    label,ov,drive,names=a; r=[]
    for n in names:
        x=SEG[n]
        if label=='conv': y,_=conventional(x,sr,drive)
        elif label=='conv200': y,_=conventional(x,sr,drive,200)
        else: y,_=run(x,sr,drive,ov=ov)
        s=sdr(x,y); r.append((n,round(M.integrated_loudness(y.astype(float)),2),round(s[0],1),round(s[1],1),round(float(tp(y)),2)))
    k,_t=kickpad(); y=conventional(np.stack([k,k],1),sr,drive,50 if label=='conv' else 200)[0] if label.startswith('conv') else run(k,sr,drive,ov=ov)[0]
    return label,drive,r,round(padmod(y),1)
def table(cfgs,drives=(6,),names=None):
    names=names or NAMES
    for n in names: SEG[n]=clip_seg(n)
    with ProcessPoolExecutor(4) as ex:
        for l,d,r,m in ex.map(job,[(l,o,d,names) for d in drives for l,o in cfgs]):
            print(f'{l:10s} +{d}dB  '+' | '.join(f'{n[:6]} {a} LUFS sdr {b}/{c} tp {t}' for n,a,b,c,t in r)+f' | mod.pad {m} dB',flush=True)
if __name__=='__main__':
    B={}; c=[('conv',B),('conv200',B),('novo',B)]
    if len(sys.argv)>2: c+= [('B0',{8:0}),('B1.5',{8:1.5}),('B5',{8:5}),('nop',{9:1e9}),('ch200',{9:200}),('ch800',{9:800}),('rel/2',{0:110,1:65,2:35,3:18}),('relx1.6',{0:350,1:200,2:110,3:56}),('hold3',{17:3}),('low40',{0:80})]
    table(c,(6,) if len(sys.argv)>2 else (3,6,10))
