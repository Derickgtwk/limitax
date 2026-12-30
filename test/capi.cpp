// ponte para os testes em Python (ctypes)
#include "../dsp/RadioLimiter.hpp"
#include <cstring>
static long gClamped;
extern "C" long clamped(){return gClamped;}
extern "C" int run(const float* L,const float* R,float* oL,float* oR,float* trace,float* trace3,long n,double sr,double drive,int block,const double* ov,int nov){
  radiolim::RadioLimiter r; auto&p=r.p;
  // ov: pares (indice, valor)
  for(int i=0;i<nov;++i){int k=(int)ov[2*i];double v=ov[2*i+1];
    if(k<4)p.release_ms[k]=v; else if(k==8)p.look1_ms=v; else if(k==9)p.platform_charge_ms=v;
    else if(k==10)p.platform_release_ms=v; else if(k==11)p.release3_low_ms=v; else if(k==12)p.release3_high_ms=v; else if(k<17)p.hold_ms[k-13]=v; else if(k==17)p.hold3_ms=v; else if(k==18)r.setAsymmetric(v>0.5); else if(k==19)p.overlap=v; else if(k==20)p.dc_hz=v; else if(k==21)p.look3_ms=v;}
  r.prepare(sr); r.setDrive(drive);
  int b=trace?1:block;
  for(long i=0;i<n;i+=b){int m=(int)std::min<long>(b,n-i);const float*in[2]={L+i,R+i};float*o[2]={oL+i,oR+i};r.process(in,o,m);if(trace){trace[i]=r.traceGain;trace3[i]=r.traceSafety;}}
  gClamped=r.clamped; return r.latency();}
