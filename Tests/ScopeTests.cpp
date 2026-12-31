#include "../Source/ScopeData.h"
#include "../Source/RumbleDSP.h"
#include <thread>
#include <iostream>
#include <cstdlib>
#include <limits>
void check(bool ok,const char* name){if(!ok){std::cerr<<"FAIL "<<name<<'\n';std::exit(1);} }
int main(){
 rumble::ScopeQueue queue;rumble::ScopeFrame f;
 for(uint32_t i=0;i<queue.capacity;++i){f.sample=i;check(queue.push(f),"queue capacity");}
 check(!queue.push(f)&&queue.dropped==1,"full queue drops visual data without blocking");
 for(uint32_t i=0;i<queue.capacity;++i){check(queue.pop(f)&&f.sample==i,"FIFO exact order");}check(!queue.pop(f),"empty queue");
 std::thread producer([&]{for(uint64_t i=0;i<500000;++i){rumble::ScopeFrame a;a.sample=i;a.kickL=float(i);while(!queue.push(a))std::this_thread::yield();}});
 for(uint64_t i=0;i<500000;++i){while(!queue.pop(f))std::this_thread::yield();check(f.sample==i&&f.kickL==float(i),"concurrent FIFO publication integrity");}producer.join();
 {// Host-synchronized windows: 1 beat .. 8 bars from host tempo and meter.
  rumble::ScopeHistory history;
  for(uint64_t i=0;i<48000*10;++i){f={};f.sample=i;f.ppq=double(i)/24000;f.bpm=120;f.barBeats=4;f.barStart=std::floor(f.ppq/4)*4;f.flags=rumble::synced|rumble::playing;f.kickL=std::sin(float(i)*.01f);f.wetL=-.5f;history.append(f);}
  const double now=48000*10-1;const double ppqNow=now/24000;
  for(double span:{1.,2.,4.,8.,16.,32.}){auto w=history.hostWindow(span);
   check(w.valid&&std::abs(w.length-span*24000)<1e-6,"window length = beats x host tempo");
   const double anchorBeat=std::floor((ppqNow+1e-9)/span)*span;check(std::abs(w.start-(now-(ppqNow-anchorBeat)*24000))<1e-6,"window anchored to host bar grid");}
  // 3/4 time: bar windows follow the host time signature.
  f.sample=48000*10;f.ppq=f.sample/24000.0;f.barBeats=3;f.barStart=std::floor(f.ppq/3)*3;f.flags=rumble::synced|rumble::playing;history.append(f);
  check(history.hostWindow(3*8).length==24*24000,"8 bars in 3/4 = 24 beats");
  auto r=history.range(1000,1064);check(r.valid&&r.lo[rumble::wetL]==-.5f&&r.hi[rumble::kickL]<=1&&r.lo[rumble::kickL]>=-1,"raw signed extrema, unnormalized");
  auto wide=history.range(0,48000*8);check(wide.valid&&wide.hi[rumble::kickL]>.99f&&wide.lo[rumble::kickL]<-.99f,"bucketed min/max preserves peaks over 8 bars");
  f.sample=48000*10+1;f.flags=rumble::discontinuity|rumble::synced;f.bpm=90;history.append(f);check(history.size()==1,"seek/tempo discontinuity clears old timeline");
  f.sample=48000*10+2;f.flags=0;history.append(f);check(!history.hostWindow(4).valid,"missing host position: window explicitly invalid");
  f.sample=48000*10+3;f.rate=192000;f.bpm=20;f.barBeats=16;f.flags=rumble::synced;history.append(f);check(history.hostWindow(8*16).limited,"very long windows explicitly report bounded history");
 }
 for(double rate:{44100.,48000.,96000.,192000.}){
  rumble::Settings p;p.dryGainDb=-60;p.rumbleGainDb=0;rumble::Engine e;e.prepare(rate,p);double wetEnergy=0,kickEnergy=0;
  std::array<float,17> reference{};int dp=0;unsigned triggers=0;
  for(int i=0;i<int(rate);++i){float t=float(i%int(rate*.5))/float(rate);float x=.7f*std::sin(2*rumble::pi*52*t)*std::exp(-t*20);reference[dp]=x;dp=(dp+1)%17;auto y=e.tick(x,-x*.6f);check(e.scopeKick[0]==reference[dp],"kick tap is latency aligned before Dry Gain");check(y==e.scopeWet,"wet tap equals isolated final wet output");check(e.duckGain>=0&&e.duckGain<=1,"actual duck control uses normalized scale");wetEnergy+=y[0]*y[0];kickEnergy+=e.scopeKick[0]*e.scopeKick[0];triggers+=e.scopeTrigger;}
  check(wetEnergy>0&&kickEnergy>0&&triggers==e.triggerCount,"actual runtime data and delayed DSP trigger");
  p.rumbleGainDb=-60;e.set(p);for(int i=0;i<int(rate*.1);++i)e.tick(.1f,.1f);check(e.scopeWet[0]==0&&e.scopeWet[1]==0,"wet mute is silent after gain, kick remains visible");check(e.scopeKick[0]==.1f,"dry mute does not erase reference");
 }
 std::cout<<"PASS concurrent bounded FIFO, overflow, raw + bucketed history, 1 beat-8 bar host windows, limits, exact latency and wet/dry taps at 4 sample rates\n";
}
