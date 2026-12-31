#pragma once
#include <array>
#include <vector>
#include <cmath>
#include <algorithm>

namespace reference_v131 {
inline float levelFromDb(float db){return db<=-60.f?0.f:std::pow(10.f,db/20.f);}
inline float dbFromLevel(float gain){return gain<=0? -60.f:std::max(-60.f,20.f*std::log10(gain));}
constexpr double pi = 3.14159265358979323846;
struct Settings {
    float mono=130, duckFreq=250, amount=.65f, recovery=180;
    float dryGainDb=0,rumbleGainDb=-9;
    float size=.65f, decay=1.8f, drive=.35f, tone=0, filter=0;
    bool fullMono=false, bypass=false;
};
struct Ramp {
    float value=0, target=0, step=0; int remaining=0, length=1;
    void reset(double sr, double seconds, float initial) {length=std::max(1,int(sr*seconds)); value=target=initial; remaining=0;}
    void set(float x) {if(x!=target){target=x;remaining=length;step=(target-value)/float(length);}}
    float next(){if(remaining>0){value+=step;if(--remaining==0)value=target;}return value;}
};
struct Pole {
    float z=0;
    float tick(float x,float a){z+=a*(x-z);return z;}
};
// Topology-preserving state-variable filter: smooth, stable cutoff automation.
// Double integrator state preserves accuracy at 20 Hz and high sample rates.
struct SVF {
    double ic1=0,ic2=0;
    std::array<float,2> tick(float x,double g,double k){
        const double v1=(ic1+g*(double(x)-ic2))/(1+g*(g+k));
        const double v2=ic2+g*v1;
        ic1=2*v1-ic1;ic2=2*v2-ic2;
        return {float(v2),float(double(x)-k*v1-v2)}; // low, high
    }
};
// Eight-pole Butterworth high-pass on Side only; Mid is never filtered.
// This is the final wet stage, after all stereo nonlinear/filter memories.
class WetMono {
    std::array<SVF,4> sideFilters{};
    double sampleRate=48000;
public:
    void prepare(double sr){sampleRate=sr;sideFilters={};}
    std::array<float,2> tick(float left,float right,float crossover,float fullMono){
        const float mid=(left+right)*.5f;
        float side=(left-right)*.5f;
        const double g=std::tan(pi*double(crossover)/sampleRate);
        constexpr std::array<double,4> damping{1.9615705608064609,1.6629392246050905,1.1111404660392046,.3901806440322565};
        for(size_t i=0;i<sideFilters.size();++i)side=sideFilters[i].tick(side,g,damping[i])[1];
        side*=1-fullMono;
        return {mid+side,mid-side};
    }
};
// 4x FIR oversampling of only the bass enhancement, not the clean signal.
// The returned value is (saturated bass - clean bass). The two 65-tap FIRs
// contribute 16 base-rate samples; no FIR coloration is imposed at Drive=0.
class Saturator {
    std::array<float,65> taps{},hi{};
    std::array<float,17> input{};int ip=0,hp=0;
public:
    static constexpr int latency=16;
    void prepare(){
        input.fill(0);hi.fill(0);ip=hp=0;double sum=0;
        for(int k=0;k<65;++k){double t=k-32;
            double h=t==0?.225:std::sin(2*pi*.1125*t)/(pi*t);
            h*=.42-.5*std::cos(2*pi*k/64)+.08*std::cos(4*pi*k/64);
            taps[k]=float(h);sum+=h;
        }
        for(auto& t:taps)t/=float(sum);
    }
    float tick(float x,float drive){
        input[ip]=x;float result=0;
        const float gain=1+1.2f*drive,weight=1+1.6f*drive;
        const float blend=.25f*drive;
        for(int phase=0;phase<4;++phase){
            float up=0;
            for(int k=phase,j=0;k<65;k+=4,++j)up+=4*taps[k]*input[(ip-j+34)%17];
            hi[hp]=drive>0?weight*(up+blend*(std::tanh(gain*up)/gain-up))-up:0;
            if(phase==0)for(int k=0;k<65;++k)result+=taps[k]*hi[(hp-k+130)%65];
            hp=(hp+1)%65;
        }
        ip=(ip+1)%17;return result;
    }
};
class BassDrive {
    SVF split,colour;
    Saturator enhancement;
    std::array<float,17> delay{};int pos=0;
    double splitG=0,colourG=0;
public:
    void prepare(double sr){split={};colour={};enhancement.prepare();delay.fill(0);pos=0;
        splitG=std::tan(pi*220/sr);colourG=std::tan(pi*700/sr);
    }
    float tick(float x,float drive){
        const float bass=split.tick(x,splitG,1.4142135623730951)[0];
        const float delta=enhancement.tick(bass,drive);
        const float shaped=colour.tick(delta,colourG,1.4142135623730951)[0];
        delay[pos]=x;pos=(pos+1)%17;
        // Explicit clean endpoint also suppresses residual enhancement memories.
        return (delay[pos]+shaped*std::min(1.f,drive*100))*(1+.8f*drive);
    }
};
class Engine {
    struct Line {std::vector<float> data;int pos=0;float damp=0;
        float read(float delay) const {float p=float(pos)-delay;while(p<0)p+=float(data.size());int a=int(p);int b=(a+1)%int(data.size());return data[a]+(p-a)*(data[b]-data[a]);}
        void push(float x){data[pos]=x;pos=(pos+1)%int(data.size());}
    };
    std::array<Line,8> lines;
    static constexpr std::array<float,8> times{.0297f,.0371f,.0411f,.0437f,.0533f,.0617f,.0719f,.0793f};
    std::array<BassDrive,2> sat;
    std::array<Pole,2> tilt,lp,hp,duck;
    WetMono mono;
    std::array<std::array<float,17>,2> dryDelay{};
    std::array<float,17> duckDelay{};int dp=0;
    double sr=48000;float fast=0,slow=0,peak=0,ducker=0,duckSmooth=0;int refractory=0,hold=0;
    bool armed=true;
    enum {Mono,DuckFreq,Amount,Recovery,DryLevel,WetLevel,Size,Decay,Drive,Tone,Filter,Full,Bypass,Count};
    std::array<Ramp,Count> sm;
    float coefficient(float freq) const {return float(1-std::exp(-2*pi*std::min(float(sr*.45),freq)/sr));}
public:
    float inputPeak=0,outputPeak=0,duckGain=1,wetPeak=0,actualMonoHz=130;
    unsigned triggerCount=0;
    static constexpr int latency=Saturator::latency;
    void set(const Settings& p){
        const std::array<float,Count> v{p.mono,p.duckFreq,p.amount,p.recovery,levelFromDb(p.dryGainDb),levelFromDb(p.rumbleGainDb),p.size,p.decay,p.drive,p.tone,p.filter,float(p.fullMono),float(p.bypass)};
        for(int i=0;i<Count;++i)sm[i].set(v[i]);
    }
    void prepare(double sampleRate,const Settings& p={}){
        sr=sampleRate;
        for(auto& l:lines){l.data.assign(size_t(sr*.19)+4,0);l.pos=0;l.damp=0;}
        for(auto& s:sat)s.prepare(sr);
        tilt={};lp={};hp={};duck={};mono.prepare(sr);dryDelay={};duckDelay={};dp=0;
        fast=slow=peak=ducker=duckSmooth=0;refractory=hold=0;armed=true;
        set(p);for(int i=0;i<Count;++i)sm[i].reset(sr,i==Size?.20:.03,sm[i].target);
        inputPeak=outputPeak=wetPeak=0;duckGain=1;triggerCount=0;
    }
    // Called only after prepare; no allocations, locks, or external calls.
    std::array<float,2> tick(float left,float right){
        if(!std::isfinite(left))left=0;if(!std::isfinite(right))right=0;
        std::array<float,Count> p;for(int i=0;i<Count;++i)p[i]=sm[i].next();
        float level=std::max(std::abs(left),std::abs(right));
        fast+=float(1-std::exp(-1/(sr*(level>fast?.001:.030))))*(level-fast);
        slow+=float(1-std::exp(-1/(sr*.070)))*(level-slow);
        peak=std::max(fast,peak*float(std::exp(-1/(sr*.5))));
        if(refractory>0)--refractory;
        if(fast<slow*1.1f || fast<peak*.22f)armed=true;
        if(armed && refractory==0 && fast>std::max(.00003f,slow*1.6f)){
            ++triggerCount;ducker=1;hold=int(sr*.008);refractory=int(sr*.09);armed=false;
        }
        if(hold>0)--hold;else ducker*=float(std::exp(-1/(sr*p[Recovery]*.001)));
        float dc=float(1-std::exp(-1/(sr*(ducker>duckSmooth?.0015:.003))));
        duckSmooth+=dc*(ducker-duckSmooth);
        duckDelay[dp]=duckSmooth;
        int delayed=(dp+1)%17;
        float env=duckDelay[delayed];
        dryDelay[0][dp]=left;dryDelay[1][dp]=right;
        float dryL=dryDelay[0][delayed],dryR=dryDelay[1][delayed];dp=delayed;
        std::array<float,8> v;
        float sizeScale=.55f+1.45f*p[Size];
        const float dampCoeff=coefficient(6500);
        for(int i=0;i<8;++i){float y=lines[i].read(float(sr)*times[i]*sizeScale);lines[i].damp+=dampCoeff*(y-lines[i].damp);v[i]=lines[i].damp;}
        // Orthogonal Hadamard feedback: unitary mixing, independent T60 per line.
        auto h=v;
        for(int span=1;span<8;span*=2)for(int b=0;b<8;b+=2*span)for(int j=0;j<span;++j){float a=h[b+j],c=h[b+j+span];h[b+j]=a+c;h[b+j+span]=a-c;}
        for(int i=0;i<8;++i){
            float g=std::pow(10.f,-3*times[i]*sizeScale/p[Decay]);
            float input=(i%2?right:left)*(i%3==0?-.25f:.25f)*(1-p[Bypass]);
            float feedback=h[i]*.3535533906f*g;
            // Safety bound is outside normal operating levels and only inside feedback.
            lines[i].push(std::clamp(input+feedback,-16.f,16.f));
        }
        std::array<float,2> wet{(v[0]+v[2]-v[4]+v[6])*.5f,(v[1]-v[3]+v[5]+v[7])*.5f};
        for(int c=0;c<2;++c){
            wet[c]=sat[c].tick(wet[c],p[Drive]);
            float low=tilt[c].tick(wet[c],coefficient(700));
            float g=std::pow(10.f,p[Tone]*6/20);
            wet[c]=low/g+(wet[c]-low)*g;
            float f=p[Filter];
            float cutoff=f<0?20000*std::pow(40.f/20000,-f):20*std::pow(6000.f/20,f);
            float lo=lp[c].tick(wet[c],coefficient(cutoff));
            float hi=wet[c]-hp[c].tick(wet[c],coefficient(cutoff));
            float blend=std::min(1.f,std::abs(f)*20);
            wet[c]+=blend*((f<0?lo:hi)-wet[c]);
        }
        float affected=p[Amount]*env;
        // Complementary split: x + (gain-1)*LP(x), exactly x at zero amount.
        // Final endpoint smoothly extends the attenuation to the full band.
        float full=std::clamp((p[DuckFreq]-19000.f)/1000.f,0.f,1.f);
        for(int c=0;c<2;++c){float low=duck[c].tick(wet[c],coefficient(p[DuckFreq]));wet[c]-=affected*(low+full*(wet[c]-low));}
        wet=mono.tick(wet[0],wet[1],p[Mono],p[Full]);actualMonoHz=p[Mono];
        duckGain=1-affected;
        wetPeak=std::max(std::abs(wet[0]),std::abs(wet[1]));
        float outL=dryL*p[DryLevel]+wet[0]*p[WetLevel],outR=dryR*p[DryLevel]+wet[1]*p[WetLevel];
        outL=outL*(1-p[Bypass])+dryL*p[Bypass];outR=outR*(1-p[Bypass])+dryR*p[Bypass];
        inputPeak=level;outputPeak=std::max(std::abs(outL),std::abs(outR));
        return {outL,outR};
    }
};
}
