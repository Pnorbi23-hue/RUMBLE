#include "../Source/RumbleDSP.h"
#include <iostream>
#include <cstdlib>
void check(bool ok,const char* name){if(!ok){std::cerr<<"FAIL "<<name<<'\n';std::exit(1);}}
int main(){
 // Size transitions: crossfaded stationary taps, no abrupt step or clipping.
 for(double sr:{44100.,48000.,96000.,192000.}){
  rumble::Settings p;p.size=1;p.decay=6;p.drive=0;p.body=0;p.amount=0;p.dryGainDb=-60;p.rumbleGainDb=0;
  rumble::Engine now;now.prepare(sr,p);float step=0,last=0,peak=0;
  for(int n=0;n<int(sr*4);++n){if(n==int(sr*2)){p.size=0;now.set(p);}float x=.15f*std::sin(2*rumble::pi*220*n/sr);auto a=now.tick(x,x);
   if(n>=int(sr*2)&&n<int(sr*2.3)){step=std::max(step,std::abs(a[0]-last));peak=std::max(peak,std::abs(a[0]));}last=a[0];}
  std::cout<<sr<<" Hz Size transition: max step "<<step<<"; peak "<<peak<<'\n';
  check(step<.03&&peak<1,"Size step avoids abrupt clicks or clipping on nominal tone");
  p.drive=1;p.body=1;p.decay=12;p.size=0;now.prepare(sr,p);peak=0;
  for(int n=0;n<int(sr*5);++n){if(n%127==0){p.size=(n/127)%2?1.f:0.f;now.set(p);}float t=float(n%int(sr*.5))/float(sr);float x=.6f*std::sin(2*rumble::pi*52*t)*std::exp(-t*15);auto y=now.tick(x,x);check(std::isfinite(y[0])&&std::isfinite(y[1]),"rapid Size automation finite");peak=std::max({peak,std::abs(y[0]),std::abs(y[1])});}
  check(peak<4,"rapid Size automation bounded with maximum Body, Drive and Decay");std::cout<<"Rapid Size automation peak: "<<peak<<'\n';
 }
 // RELEASE-BLOCKING REGRESSION: fresh reset + zero input must stay exactly
 // silent while Size is swept/automated (v1.4.0 read past the delay buffer).
 for(double sr:{44100.,48000.,88200.,96000.,192000.})for(int stride:{1,7,64,512}){
  rumble::Settings p;p.size=0;p.decay=12;p.drive=1;p.body=1;p.dryGainDb=-60;p.rumbleGainDb=6;rumble::Engine e;e.prepare(sr,p);
  for(int n=0;n<int(sr*6);++n){if(n%stride==0){p.size=float((n/stride)%997)/996.f;e.set(p);}auto y=e.tick(0,0);check(y[0]==0&&y[1]==0,"silent input stays exactly silent during Size sweep");}
 }
 std::cout<<"PASS silent input exactly zero during Size sweeps (5 rates x 4 automation strides)\n";
 // Existing tails stay stable and decay while Size and Decay move.
 for(double sr:{44100.,96000.}){
  rumble::Settings p;p.size=.5f;p.decay=8;p.amount=0;p.dryGainDb=-60;p.rumbleGainDb=0;rumble::Engine e;e.prepare(sr,p);float peak=0,early=0,late=0;
  for(int n=0;n<int(sr*.3);++n){float t=float(n/sr);float x=.8f*std::sin(float(2*rumble::pi)*52*t)*std::exp(-t*12);auto y=e.tick(x,x);peak=std::max(peak,std::abs(y[0]));}
  for(int n=0;n<int(sr*8);++n){if(n%997==0){p.size=float((n/997)%2);p.decay=(n/997)%3?8.f:2.f;e.set(p);}auto y=e.tick(0,0);float a=std::max(std::abs(y[0]),std::abs(y[1]));check(std::isfinite(a),"tail finite under Size/Decay automation");if(n<int(sr))early=std::max(early,a);if(n>int(sr*7))late=std::max(late,a);}
  check(early<=peak*1.5f&&late<early,"tail stays bounded by excitation peak and keeps decaying while Size/Decay change");
  std::cout<<sr<<" Hz tail under automation: excitation peak "<<peak<<", first second "<<early<<", last second "<<late<<'\n';
 }
 std::cout<<"ALL SIZE REGRESSIONS PASSED\n";
}
