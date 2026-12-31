#include "../Source/RumbleDSP.h"
#include <iostream>
#include <random>
#include <cstdlib>
#include <new>
#include <chrono>
static bool audio=false;static size_t allocations=0;
void* operator new(std::size_t n){if(audio)++allocations;if(auto p=std::malloc(n))return p;throw std::bad_alloc();}
void operator delete(void* p) noexcept {std::free(p);}
void operator delete(void* p,std::size_t) noexcept {std::free(p);}
void* operator new[](std::size_t n){return ::operator new(n);}
void operator delete[](void* p) noexcept {::operator delete(p);}
void operator delete[](void* p,std::size_t) noexcept {::operator delete(p);}
void check(bool ok,const char* name){if(!ok){std::cerr<<"FAIL: "<<name<<'\n';std::exit(1);}}
float kick(int n,double sr,float pitch=52,float tail=.16f){float t=float(n/sr);return .8f*std::sin(float(2*rumble::pi)*(pitch*t+1.8f*(1-std::exp(-t*60))))*std::exp(-t/tail);}
int main(){
 for(double sr:{44100.,48000.,88200.,96000.,192000.}){
  rumble::Settings p;p.dryGainDb=0;p.rumbleGainDb=-60;rumble::Engine e;e.prepare(sr,p);
  std::array<std::array<float,17>,2> ref{};int index=0;std::mt19937 rng(123);std::uniform_real_distribution<float> d(-.8f,.8f);
  audio=true;
  for(int n=0;n<3000;++n){float l=d(rng),r=d(rng);ref[0][size_t(index)]=l;ref[1][size_t(index)]=r;index=(index+1)%17;auto y=e.tick(l,r);check(y[0]==ref[0][size_t(index)]&&y[1]==ref[1][size_t(index)],"transparent 16-sample dry delay");}
  audio=false;
  p.dryGainDb=-60;p.rumbleGainDb=0;e.prepare(sr,p);auto first=e.tick(1,0);check(first[0]==0&&first[1]==0,"100% wet excludes direct input");
  for(int n=0;n<int(sr*.01);++n){auto y=e.tick(0,0);check(y[0]==0&&y[1]==0,"wet has no pre-reverb dry leakage");}
  p.amount=0;e.prepare(sr,p);double energy=0,stereo=0;
  for(int n=0;n<int(sr);++n){float x=kick(n,sr);auto y=e.tick(x,x);check(e.duckGain==1,"0% amount is unity shaper gain");energy+=y[0]*y[0];stereo+=std::abs(y[0]-y[1]);}
  check(energy>1e-5&&stereo>.01,"stereo reverb from mono kick");
  p.fullMono=true;p.amount=1;e.prepare(sr,p);
  for(int n=0;n<int(sr*.5);++n){auto y=e.tick(kick(n,sr),kick(n,sr,73));check(y[0]==y[1],"full mono wet channels identical");}
  p.fullMono=false;e.prepare(sr,p);
  for(int n=0;n<int(sr*.2);++n)e.tick(kick(n,sr),kick(n,sr,80));
  p.fullMono=true;e.set(p);
  for(int n=0;n<int(sr*.1);++n){auto y=e.tick(0,0);if(n>int(sr*.04))check(y[0]==y[1],"full mono after automated transition with stereo filter memory");}
  p={};p.decay=12;p.size=1;p.drive=1;p.body=1;p.dryGainDb=-60;p.rumbleGainDb=6;e.prepare(sr,p);
  audio=true;
  for(int n=0;n<int(sr*2);++n){
   if(n%127==0){const int k=n/127;p.size=float(k%2);p.reverbHighCut=k%3?100.f:20000.f;p.characterHighCut=k%5?20000.f:100.f;p.shaperLowCut=k%2?20.f:1000.f;p.mono=k%2?20.f:250.f;p.fullMono=k%2;p.tone=float(k%3)-1;p.shaperHost=k%4==0;p.shaperRate=k%6;e.set(p);e.setTransport(k%3!=0,k%2,k*.37,40+k%300);}
   float x=kick(n%int(sr*.24),sr,35+float((n/127)%90),.3f);auto y=e.tick(x,-x*.8f);check(std::isfinite(y[0])&&std::isfinite(y[1])&&std::abs(y[0])<32&&std::abs(y[1])<32,"extremes and rapid automation finite and bounded");
  }
  audio=false;
  std::cout<<"PASS "<<sr<<" Hz: dry, wet, unity shaper, stereo, full mono, extreme automation\n";
 }
 check(allocations==0,"no audio-thread memory allocations");
 rumble::Engine e;rumble::Settings p;p.amount=0;e.prepare(48000,p);double energy=0;
 for(int n=0;n<48000*15;++n){auto y=e.tick(n<48000?kick(n,48000):0,0);if(n>48000*14)energy+=y[0]*y[0]+y[1]*y[1];}
 check(energy<1e-10,"reverb tail decays to silence");
 rumble::Character ch;ch.prepare(48000);auto clean=rumble::CharacterControl::from(0,0,0);int peakAt=0;float peak=0;
 for(int n=0;n<100;++n){float y=ch.tick(n==0?1.f:0.f,clean);if(std::abs(y)>peak){peak=std::abs(y);peakAt=n;}}
 check(peakAt==16&&peak==1,"0% Body/Drive is the clean signal delayed 16 samples");
 for(float pitch:{30.f,52.f,110.f})for(float tail:{.05f,.2f,.6f})for(float level:{.002f,.2f,1.f}){
  e.prepare(48000);for(int n=0;n<72000;++n){float x=level*kick(n,48000,pitch,tail);e.tick(x,x);}
  check(e.triggerCount==1,"kick detector triggers once per long/short, low/high level kick");
 }
 std::cout<<"PASS single trigger for 27 kick pitch / tail / level combinations\n";
 auto start=std::chrono::steady_clock::now();p={};p.body=1;p.drive=1;e.prepare(48000,p);
 for(int n=0;n<48000*2;++n)e.tick(kick(n%24000,48000),0);
 auto ms=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count();
 std::cout<<"PASS tail decay, 16-sample latency, zero allocations. 2 s stereo DSP at max character: "<<ms<<" ms\n";
}
