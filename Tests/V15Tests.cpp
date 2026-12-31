// RUMBLE 1.5 measured DSP requirements: filters, character, mono, shaper, levels.
#include "../Source/RumbleDSP.h"
#include <complex>
#include <iostream>
#include <iomanip>
#include <cstdlib>
using namespace rumble;
static void check(bool v,const char* m){if(!v){std::cerr<<"FAIL "<<m<<'\n';std::exit(1);}}
struct Bin {
    double freq,sr;std::complex<double> sum{0,0};int count=0;
    void add(float x,int n){double t=-2*pi*freq*n/sr;sum+=double(x)*std::complex<double>(std::cos(t),std::sin(t));++count;}
    double amplitude()const{return 2*std::abs(sum)/count;}
};
static double db(double r){return 20*std::log10(std::max(1e-15,r));}
static float sine(double f,int n,double sr){return float(std::sin(2*pi*f*n/sr));}
static float kick(int n,double sr){float t=float(n%int(sr*.5))/float(sr);return .8f*std::sin(float(2*pi)*(52*t+1.8f*(1-std::exp(-t*60))))*std::exp(-t/.16f);}
// Steady-state response of one Filter24 mode at a test frequency.
static double response(bool low,double fc,double f,double sr){
    Filter24 flt;Bin bin{f,sr};const double g=prewarp(fc,sr);
    for(int n=0;n<int(sr*2);++n){float y=low?flt.lowpass(sine(f,n,sr),g):flt.highpass(sine(f,n,sr),g);if(n>=int(sr))bin.add(y,n);}
    return db(bin.amplitude());
}
int main(){
 std::cout<<std::fixed<<std::setprecision(2);
 // 1. Real 24 dB/octave low-pass (reverb + character high cuts) and high-pass
 //    (shaper low cut, Side mono): keep rolling off, never a shelf.
 for(double sr:{44100.,48000.,96000.}){
  const double lp1=response(true,250,1000,sr),lp2=response(true,250,2000,sr),lp3=response(true,250,8000,sr);
  check(std::abs(response(true,1000,1000,sr)+3.01)<.1,"LP -3 dB at cutoff (Butterworth)");
  check(std::abs(lp2-lp1+24)<2.5,"LP slope ~24 dB/octave (1k->2k, cutoff 250 Hz)");check(lp3<lp2-20,"LP keeps rolling off above cutoff (no shelf)");
  check(std::abs(response(true,1000,100,sr))<.05,"LP passband flat");
  const double hp1=response(false,200,50,sr),hp2=response(false,200,25,sr);
  check(std::abs(hp1-hp2-24)<1,"HP slope ~24 dB/octave (50->25 Hz)");check(std::abs(response(false,200,2000,sr))<.05,"HP passband flat");
  std::cout<<"Filter24 @"<<sr<<": LP250 1k "<<lp1<<" 2k "<<lp2<<" 8k "<<lp3<<" dB; HP200 50 Hz "<<hp1<<" 25 Hz "<<hp2<<" dB\n";
 }
 // 2. Engine wiring: Reverb high cut removes upper content of the wet output;
 //    Character high cut sits AFTER the distortion and removes its harmonics,
 //    which a reverb-side cut cannot do.
 auto upper=[](Settings p){p.dryGainDb=-60;p.rumbleGainDb=0;p.amount=0;Engine e;e.prepare(48000,p);Filter24 hi;double energy=0;
  for(int n=0;n<48000*4;++n){float x=.6f*sine(55,n,48000)*float(n%24000<9000)+.15f*sine(3000,n,48000);auto y=e.tick(x,x);float h=hi.highpass(y[0],prewarp(5000,48000));if(n>48000)energy+=h*h;}
  return 10*std::log10(energy+1e-30);};
 {Settings open;double base=upper(open);Settings rev;rev.reverbHighCut=500;double cut=upper(rev);
  check(cut<base-40,"Reverb high cut audibly removes upper frequencies");std::cout<<"Reverb high cut 500 Hz: >5 kHz energy change "<<cut-base<<" dB\n";
  Settings driven;driven.drive=1;driven.body=1;driven.reverbHighCut=500;double revOnly=upper(driven);
  driven.reverbHighCut=20000;driven.characterHighCut=500;double charCut=upper(driven);
  check(charCut<revOnly-30,"Character high cut removes distortion harmonics the reverb cut cannot");
  std::cout<<"Drive 100%: >5 kHz with reverb cut "<<revOnly<<" dB, with character cut "<<charCut<<" dB\n";}
 // 3. Character: substantially heavier/dirtier; bass kept; DC, level, finite.
 {double cleanHigh=0,cleanBass=0;double prevHigh=-1e9;
  for(float drive:{0.f,.25f,.5f,.75f,1.f})for(float body:{0.f,1.f}){
   Settings p;p.dryGainDb=-60;p.rumbleGainDb=0;p.amount=0;p.drive=drive;p.body=body;Engine e;e.prepare(48000,p);SVF lo,hi;double bass=0,high=0,dc=0;float peak=0;int count=0;
   for(int n=0;n<48000*6;++n){auto y=e.tick(kick(n,48000),kick(n,48000));check(std::isfinite(y[0])&&std::isfinite(y[1]),"character finite");float m=(y[0]+y[1])*.5f;
    if(n>96000){float b=lo.tick(m,prewarp(150,48000),1.414)[0],h=hi.tick(m,prewarp(2000,48000),1.414)[1];bass+=b*b;high+=h*h;dc+=m;++count;peak=std::max(peak,std::abs(y[0]));}}
   const double bassDb=10*std::log10(bass/count),highDb=10*std::log10(high/count);
   if(drive==0&&body==0){cleanBass=bassDb;cleanHigh=highDb;}
   if(body==0){check(highDb>=prevHigh-.5,"upper texture rises with Drive");prevHigh=highDb;check(bassDb>=cleanBass-1,"bass does not disappear as Drive rises");}
   check(std::abs(dc/count)<1e-3,"no DC offset");check(peak<1.5f,"nominal kick stays within bounded level");
   std::cout<<"Body "<<body*100<<"% Drive "<<drive*100<<"%: bass "<<bassDb-cleanBass<<" dB, >2 kHz "<<highDb-cleanHigh<<" dB, peak "<<peak<<'\n';
   if(drive==1&&body==0)check(highDb-cleanHigh>30,"Drive 100% adds >30 dB of upper harmonic texture");
   if(drive==0&&body==1)check(bassDb-cleanBass>8,"Body 100% adds >8 dB of bass weight");
  }}
 // Aliasing: 4x oversampled distortion keeps a 9 kHz tone's 21 kHz alias low.
 {Character c;c.prepare(48000);auto k=CharacterControl::from(1,1,1);Bin fund{9000,48000},alias{21000,48000};
  for(int n=0;n<48000*2;++n){float y=c.tick(.5f*sine(9000,n,48000),k);if(n>4800){fund.add(y,n);alias.add(y,n);}}
  const double rel=db(alias.amplitude()/fund.amplitude());check(rel<-25,"oversampled distortion alias >25 dB below fundamental");std::cout<<"21 kHz alias vs 9 kHz fundamental at max Drive: "<<rel<<" dB\n";}
 // 4. Mono: 24 dB/octave Side-only high-pass; Mid untouched; Full Mono exact.
 for(double sr:{44100.,48000.,96000.})for(float fc:{20.f,130.f,250.f}){
  WetMono mono;mono.prepare();Bin oct{fc*.5,sr},two{fc*.25,sr},high{4000,sr};float midError=0;const double g=prewarp(fc,sr);
  for(int n=0;n<int(sr*4);++n){float mid=.05f*sine(83,n,sr);float side=.2f*sine(fc*.5,n,sr)+.2f*sine(fc*.25,n,sr)+.1f*sine(4000,n,sr);auto y=mono.tick(mid+side,mid-side,g,0);
   if(n>=int(sr*2)){float s=(y[0]-y[1])*.5f;oct.add(s,n);two.add(s,n);high.add(s,n);midError=std::max(midError,std::abs((y[0]+y[1])*.5f-mid));}}
  const double a1=db(oct.amplitude()/.2),a2=db(two.amplitude()/.2),ah=db(high.amplitude()/.1);
  check(std::abs(a1+24.1)<1.5&&std::abs(a2+48.2)<2,"Side ~24 dB/octave below Mono frequency");check(std::abs(ah)<.05,"upper Side width preserved");check(midError<3e-8f,"Mid / centred bass unchanged");
  auto y=mono.tick(.3f,-.2f,g,1);check(y[0]==y[1],"Full Mono: identical wet channels");
  std::cout<<"Mono "<<fc<<" Hz @"<<sr<<": Side at fc/2 "<<a1<<" dB, fc/4 "<<a2<<" dB, 4 kHz "<<ah<<" dB\n";
 }
 // Measured on the isolated final wet output of the full engine, max Drive.
 {Settings p;p.dryGainDb=-60;p.rumbleGainDb=0;p.drive=1;p.body=1;p.amount=0;p.mono=20;Engine wide,narrow;wide.prepare(48000,p);p.mono=250;narrow.prepare(48000,p);
  Bin lw{40,48000},ln{40,48000},hw{3000,48000},hn{3000,48000};double midError=0;
  for(int n=0;n<48000*4;++n){float mid=.04f*sine(50,n,48000)+(n%24000<100?.1f:0.f),side=.12f*sine(40,n,48000)+.05f*sine(3000,n,48000);auto a=wide.tick(mid+side,mid-side),b=narrow.tick(mid+side,mid-side);
   if(n>=96000){lw.add((a[0]-a[1])*.5f,n);ln.add((b[0]-b[1])*.5f,n);hw.add((a[0]-a[1])*.5f,n);hn.add((b[0]-b[1])*.5f,n);midError=std::max(midError,double(std::abs((a[0]+a[1]-b[0]-b[1])*.5f)));}}
  const double lo=db(ln.amplitude()/lw.amplitude()),hi=db(hn.amplitude()/hw.amplitude());
  check(lo<-35,"engine wet output: 40 Hz Side strongly reduced by 250 Hz Mono");check(std::abs(hi)<.3,"engine wet output: 3 kHz Side preserved");check(midError<1e-6,"engine Mid unchanged by Mono setting");
  std::cout<<"Engine wet (Drive/Body 100%): Mono 250 vs 20 Hz, 40 Hz Side "<<lo<<" dB, 3 kHz Side "<<hi<<" dB\n";}
 // 5. Shaper low cut: correct direction, 20-1000 Hz, on the shaped branch.
 {auto band=[](float lowCut,double f){Settings p;p.dryGainDb=-60;p.rumbleGainDb=0;p.amount=0;p.shaperLowCut=lowCut;p.decay=6;Engine e;e.prepare(48000,p);Bin b{f,48000};
   for(int n=0;n<48000*4;++n){float x=.2f*sine(f,n,48000);auto y=e.tick(x,x);if(n>96000)b.add(y[0]+y[1],n);}return b.amplitude();};
  const double low=db(band(1000,250)/band(20,250)),high=db(band(1000,4000)/band(20,4000));
  check(low<-20,"low cut 1000 Hz attenuates 250 Hz (below cutoff)");check(std::abs(high)<.5,"low cut passes content above cutoff");
  std::cout<<"Shaper low cut 1000 Hz: 250 Hz "<<low<<" dB, 4 kHz "<<high<<" dB\n";}
 // 6. Shaper at 100% amount (primary use): exact zero plateaus.
 for(double sr:{44100.,48000.,96000.}){
  // Host sync, GATE curve: zero for phase [0,0.35], 1/4 note at 128 BPM.
  Settings p;p.dryGainDb=-60;p.rumbleGainDb=0;p.amount=1;p.shaperHost=true;p.shaperRate=3;Engine e;e.setCurve(curveTemplate(2));e.prepare(sr,p);
  const double bpm=128,spb=60/bpm*sr;int checked=0,boundaryChecks=0;float maxStep=0,prevGain=1;bool wetSeen=false;
  for(int block=0;block<int(sr*6/256);++block){
   const double ppq=block*256/spb+.37; // arbitrary song position: phase from host PPQ
   e.setTransport(true,true,ppq,bpm);
   for(int i=0;i<256;++i){const int n=block*256+i;auto y=e.tick(kick(n,sr),kick(n,sr));
    const double outPpq=ppq+double(i-Engine::latency)/spb;const double ph=outPpq-std::floor(outPpq);
    if(n>int(sr)&&ph>.004&&ph<.35){check(y[0]==0&&y[1]==0&&e.duckGain==0,"host sync 100%: zero plateau fully mutes wet");++checked;}
    if(n>int(sr)&&ph>.37&&std::abs(y[0])>1e-6)wetSeen=true;
    if(ph<.002||ph>.998)++boundaryChecks;
    maxStep=std::max(maxStep,std::abs(e.duckGain-prevGain));prevGain=e.duckGain;}
  }
  check(checked>int(sr*1.5)&&wetSeen&&boundaryChecks>0,"host sync plateaus checked across many cycle boundaries; open sections pass");
  check(maxStep<=float(1/(sr*.0015))+1e-6f,"edge smoothing: no gain jump larger than 1.5 ms ramp step");
  std::cout<<"Host sync @"<<sr<<": "<<checked<<" zero-plateau samples exactly muted; max gain step "<<maxStep<<'\n';
 }
 {// Audio trigger, 100%: every kick (retriggers) restarts the curve; plateau exact.
  Settings p;p.dryGainDb=-60;p.rumbleGainDb=0;p.amount=1;p.shaperRate=3;Engine e;e.setCurve(curveTemplate(2));e.prepare(48000,p);
  const int period=int(48000*.42);int lastOnset=-1,muted=0;unsigned onsets=0;
  for(int n=0;n<48000*8;++n){float t=float(n%period)/48000;float x=.8f*std::sin(float(2*pi)*(52*t+1.8f*(1-std::exp(-t*60))))*std::exp(-t/.16f);auto y=e.tick(x,x);
   if(e.scopeTrigger){lastOnset=n;++onsets;}
   // cycle = 1/4 at 120 BPM fallback = 0.5 s; GATE zero for 35% = 175 ms.
   if(lastOnset>=0&&n-lastOnset>80&&n-lastOnset<int(48000*.5*.35)-10){check(y[0]==0&&y[1]==0,"audio trigger 100%: zero plateau after each kick");++muted;}}
  check(onsets>=18&&muted>48000*2,"audio trigger restarts curve on every kick, including retriggers before the cycle ends");
  std::cout<<"Audio trigger: "<<onsets<<" kick onsets, "<<muted<<" samples verified muted\n";
  // Kick amplitude must not change the depth: same gain sequence for quiet/loud.
  Engine quiet,loud;quiet.setCurve(curveTemplate(0));loud.setCurve(curveTemplate(0));quiet.prepare(48000,p);loud.prepare(48000,p);
  float minQuiet=1,minLoud=1;int lastQ=-100,lastL=-100,maxOffset=0;
  for(int n=0;n<48000*3;++n){float x=kick(n,48000);quiet.tick(x*.05f,x*.05f);loud.tick(x,x);minQuiet=std::min(minQuiet,quiet.duckGain);minLoud=std::min(minLoud,loud.duckGain);
   if(quiet.scopeTrigger)lastQ=n;if(loud.scopeTrigger)lastL=n;if(lastQ>=0&&lastL>=0)maxOffset=std::max(maxOffset,std::abs(lastQ-lastL));}
  check(minQuiet==0&&minLoud==0&&quiet.triggerCount==loud.triggerCount&&maxOffset<=2,"kick level never sets attenuation depth (-26 dB kick: same depth, same onsets)");
 }
 {// 0% amount = unity gain; 50% interpolates to unity; automation of Amount.
  Settings p;p.amount=0;p.shaperHost=true;Engine e;e.setCurve(curveTemplate(2));e.prepare(48000,p);float mn=1;
  for(int n=0;n<48000*2;++n){if(n%512==0)e.setTransport(true,true,n/24000.0,120);e.tick(kick(n,48000),0);mn=std::min(mn,e.duckGain);}check(mn==1,"0% amount: unity shaper gain");
  p.amount=.5f;e.set(p);mn=1;for(int n=0;n<48000*2;++n){if(n%512==0)e.setTransport(true,true,n/24000.0,120);e.tick(0,0);if(n>4800)mn=std::min(mn,e.duckGain);}check(std::abs(mn-.5f)<1e-5,"50% amount: zero curve gives 0.5 gain");
 }
 {// Transport stopped in HOST SYNC falls back to audio triggering (explicit).
  Settings p;p.amount=1;p.shaperHost=true;p.dryGainDb=-60;p.rumbleGainDb=0;Engine e;e.setCurve(curveTemplate(2));e.prepare(48000,p);e.setTransport(true,false,0,120);
  bool active=true;int muted=0;for(int n=0;n<48000;++n){auto y=e.tick(kick(n,48000),kick(n,48000));active=active&&!e.shaperHostActive;if(n>200&&n<6000&&y[0]==0)++muted;}
  check(active&&muted>5000,"stopped transport: host shaping inactive, audio trigger drives curve");
 }
 // 7. Dry and Rumble gains stay independent; mutes exact.
 for(float dryDb:{-60.f,-6.f,0.f,6.f}){
  Settings p;p.dryGainDb=dryDb;p.rumbleGainDb=0;Engine combined;combined.prepare(48000,p);p.dryGainDb=-60;Engine wetOnly;wetOnly.prepare(48000,p);
  std::array<float,17> delay{};int pos=0;float error=0;
  for(int n=0;n<96000;++n){float x=.3f*sine(52,n,48000)*std::exp(-float(n%24000)/7000);delay[size_t(pos)]=x;pos=(pos+1)%17;auto a=combined.tick(x,x),b=wetOnly.tick(x,x);
   error=std::max(error,std::abs(a[0]-b[0]-delay[size_t(pos)]*levelFromDb(dryDb)));check(combined.duckGain==wetOnly.duckGain&&combined.triggerCount==wetOnly.triggerCount,"Dry Gain does not alter detector/shaper");}
  check(error<2e-7,"Dry Gain changes only the dry contribution");
 }
 for(float wetDb:{-60.f,-12.f,0.f,6.f}){
  Settings p;p.dryGainDb=0;p.rumbleGainDb=wetDb;Engine combined;combined.prepare(48000,p);p.dryGainDb=-60;p.rumbleGainDb=0;Engine wetOnly;wetOnly.prepare(48000,p);
  std::array<float,17> delay{};int pos=0;float error=0;
  for(int n=0;n<96000;++n){float x=.3f*sine(52,n,48000)*std::exp(-float(n%24000)/7000);delay[size_t(pos)]=x;pos=(pos+1)%17;auto a=combined.tick(x,x),b=wetOnly.tick(x,x);error=std::max(error,std::abs(a[0]-delay[size_t(pos)]-b[0]*levelFromDb(wetDb)));}
  check(error<2e-7,"Rumble Gain changes only the rumble contribution");
 }
 {Settings p;p.dryGainDb=p.rumbleGainDb=-60;Engine e;e.prepare(48000,p);for(int n=0;n<48000;++n){auto y=e.tick(.2f*sine(52,n,48000),.1f*sine(83,n,48000));check(y[0]==0&&y[1]==0,"both mutes give exact silence");}}
 std::cout<<"PASS independent dry/rumble gains and exact mutes\n";
 // 8. Long automated extreme render remains bounded.
 {Settings p;p.dryGainDb=-60;p.rumbleGainDb=0;p.drive=1;p.body=1;p.decay=12;p.size=1;Engine e;e.prepare(48000,p);float maxPeak=0;
  for(int n=0;n<48000*30;++n){if(n%1024==0){p.mono=n%2048?20.f:250.f;p.fullMono=n%4096==0;p.drive=n%3072?1.f:0.f;p.shaperLowCut=n%5120?20.f:1000.f;e.set(p);}float t=float(n%24000)/48000;float x=.7f*sine(50,n,48000)*std::exp(-t*10);auto y=e.tick(x,-x*.7f);
   check(std::isfinite(y[0])&&std::isfinite(y[1]),"long automated extreme render finite");maxPeak=std::max({maxPeak,std::abs(y[0]),std::abs(y[1])});}
  check(maxPeak<4,"long extreme render bounded");std::cout<<"30 s automated extreme wet render peak: "<<maxPeak<<'\n';}
 // 9. 1.5.1: switching Body/Drive to 0 must not cut filter memory off (click).
 for(int mode:{0,1}){Settings p;p.amount=0;p.dryGainDb=-60;p.rumbleGainDb=0;p.body=0;p.drive=0;Engine e;e.prepare(48000,p);Filter24 h1,h2;const Filter24::Cut hp=prewarp(6000,48000);float peak=0;
  for(int n=0;n<48000*10;++n){if(n%6007==0){const float on=(n/6007)%2?1.f:0.f;if(mode==0)p.body=on;else p.decay=on>0?12.f:.15f;e.set(p);}float x=.3f*sine(55,n,48000);auto y=e.tick(x,x);const float high=std::abs(h2.highpass(h1.highpass(y[0],hp),hp));if(n>48000)peak=std::max(peak,high);}
  std::cout<<(mode==0?"Body 0/1":"Decay min/max")<<" switching, >6 kHz peak: "<<db(peak)<<" dB\n";check(db(peak)<-95,"Body/Decay switching leaves no broadband click");}
 {Settings p;p.dryGainDb=-60;p.rumbleGainDb=0;Engine e;e.prepare(48000,p);Settings bad=p;bad.mono=bad.decay=bad.drive=bad.reverbHighCut=std::nanf("");e.set(bad);bool finite=true;double energy=0;
  for(int n=0;n<48000;++n){auto y=e.tick(kick(n,48000),0);finite=finite&&std::isfinite(y[0])&&std::isfinite(y[1]);energy+=y[0]*y[0];}check(finite&&energy>1e-6,"non-finite parameter values are ignored");}
 std::cout<<"ALL V1.5 MEASURED DSP TESTS PASSED\n";
}
