// ponte para os testes em Python (ctypes)
#include "../dsp/Saturator.hpp"
#include <cstring>
static long gClamped; static double gSatMeter[2];
extern "C" long clamped(){return gClamped;}
extern "C" int run(const float* L,const float* R,float* oL,float* oR,float* trace,float* trace3,long n,double sr,double drive,int block,const double* ov,int nov){
  radiolim::Portadora P; P.sat.setKind(0); long sw=0; bool ironOn=false,clean=false; auto&r=P.lim; auto&p=r.p;
  // ov: pares (indice, valor)
  for(int i=0;i<nov;++i){int k=(int)ov[2*i];double v=ov[2*i+1];
    if(k<4)p.release_ms[k]=v; else if(k==8)p.look1_ms=v; else if(k==9)p.platform_charge_ms=v;
    else if(k==10)p.platform_release_ms=v; else if(k==11)p.release3_low_ms=v; else if(k==12)p.release3_high_ms=v; else if(k<17)p.hold_ms[k-13]=v; else if(k==17)p.hold3_ms=v; else if(k==18)r.setAsymmetric(v>0.5); else if(k==19)p.overlap=v; else if(k==20)p.dc_hz=v; else if(k==21)p.look3_ms=v; else if(k==22)P.sat.setAmount(v); else if(k==26){P.sat.setKind((int)v);clean=v>0.5;} else if(k==27)P.sat.color.p.follow=v; else if(k==24)ironOn=v>0.5; else if(k==25){P.ironInParams.square*=v;P.ironInParams.cube*=v;} else if(k==28){p.ironOut.square*=v;p.ironOut.cube*=v;} else if(k==30)p.ironOut.dc=v; else if(k==29)for(auto&t:P.tone)t.on=v>0.5; else if(k==32)P.setBypass(v>0.5); else if(k==31)r.setThreshold(v); else if(k==34)p.algo[0].adapt=v; else if(k==35)for(auto&q:p.algo[0].release_ms)q*=v; else if(k==36)p.shakeFloor=v; else if(k==37)for(auto&q:p.algo[0].hold_ms)q*=v; else if(k==38)p.algo[1].depth=v; else if(k==39)for(auto&q:p.algo[1].release_ms)q*=v; else if(k==40)p.algo[1].platform_release_ms=v; else if(k==41)p.algo[1].attack_ms=v; else if(k==42)sw=(long)v; else if(k==33)r.setAlgorithm((int)v); else if(k==23)P.sat.setBite(v);}
  P.setIron(ironOn,clean); P.prepare(sr); r.setDrive(drive);
  int b=trace?1:block;
  for(long i=0;i<n;i+=b){int m=(int)std::min<long>(b,n-i);const float*in[2]={L+i,R+i};float*o[2]={oL+i,oR+i};if(i>n/2&&i-b<=n/2)P.meterSat[0]=P.meterSat[1]=0;if(sw&&i%sw==0)r.setAlgorithm((int)(i/sw%4));P.process(in,o,m);if(i<n*9/10){gSatMeter[0]=P.meterSat[0];gSatMeter[1]=P.meterSat[1];}if(trace){trace[i]=r.traceGain;trace3[i]=r.traceSafety;}} 
  gClamped=r.clamped; return P.latency();}
extern "C" double satmeter(){return std::max(gSatMeter[0],gSatMeter[1]);}
extern "C" double satmeter_ch(int c){return gSatMeter[c];}
// so a saturacao, sem o limiter
extern "C" void satrun(const float*L,const float*R,float*a,float*b,long n,double sr,double amt,int kind,double bite){
  radiolim::Saturator s;s.setKind(kind);s.setBite(bite);s.setAmount(amt);s.prepare(sr);const float*i[2]={L,R};float*o[2]={a,b};s.process(i,o,(int)n);}
