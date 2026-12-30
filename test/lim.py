import ctypes as C, numpy as np, os
from scipy.signal import resample_poly
_l=C.CDLL(os.path.join(os.path.dirname(os.path.abspath(__file__)),'libradiolim.so'))
F=C.POINTER(C.c_float)
_l.clamped.restype=C.c_long
def clamped(): return _l.clamped()  # amostras cortadas na ultima chamada de run()
def run(x,sr=48000,drive=0.,block=512,trace=False,ov=None,align=True):
    x=np.asarray(x,np.float32); x=np.stack([x,x],1) if x.ndim==1 else x
    n=len(x); pad=int(.05*sr)
    L,R=[np.ascontiguousarray(np.r_[x[:,c],np.zeros(pad,np.float32)]).astype(np.float32) for c in(0,1)]
    a,b,t,t3=[np.zeros(n+pad,np.float32) for _ in range(4)]
    o=np.array([v for kv in (ov or {}).items() for v in kv],float); q=lambda z:z.ctypes.data_as(F)
    lat=_l.run(q(L),q(R),q(a),q(b),q(t) if trace else None,q(t3) if trace else None,C.c_long(n+pad),C.c_double(sr),C.c_double(drive),block,o.ctypes.data_as(C.POINTER(C.c_double)),len(o)//2)
    y=np.stack([a,b],1); y=y[lat:lat+n] if align else y
    return (y,lat,t[:n],t3[:n]) if trace else (y,lat)
db=lambda v:20*np.log10(np.maximum(np.abs(v),1e-15))
def tp(y): return db(max(np.abs(resample_poly(y.astype(float),8,1,axis=0)).max(),np.abs(y).max()))
def conventional(x,sr,drive,rel_ms=50,look_ms=2,ceil=-1):
    """limiter comum: lookahead, release fixo"""
    from scipy.ndimage import maximum_filter1d
    c=10**(ceil/20); u=x*10**(drive/20)/c; need=np.maximum(0,db(np.abs(u).max(1)))
    L=int(look_ms*1e-3*sr); need=maximum_filter1d(need,L,origin=0)
    r=np.exp(-1/(rel_ms*1e-3*sr)); e=np.zeros(len(need)); s=0.
    for i,v in enumerate(need.tolist()):
        s=s*r; s=v if v>s else s; e[i]=s
    k=np.ones(L//2)/(L//2); e=np.convolve(e,k,'same')
    y=u*10**(-e/20)[:,None]; return np.clip(y,-1,1)*c,e
