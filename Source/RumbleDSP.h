#pragma once
#include <array>
#include <vector>
#include <cmath>
#include <algorithm>
#include <initializer_list>

// RUMBLE wet signal flow (all wet-only; dry kick is only latency-delayed):
//   reverb FDN -> REVERB HIGH CUT (LP 24 dB/oct) -> CHARACTER (Body/Drive, 4x
//   oversampled) -> TONE tilt -> CHARACTER HIGH CUT (LP 24 dB/oct, after the
//   distortion) -> SHAPER LOW CUT (HP 24 dB/oct) -> MONO (Side-only HP 24 dB/oct,
//   Full Mono) -> SHAPER GAIN (curve x Amount) -> RUMBLE GAIN.
// The shaped branch is the whole wet signal after the shaper low-cut: content
// removed by that low-cut is NOT re-added through an unshaped parallel path.
namespace rumble {
inline float levelFromDb(float db){return db<=-60.f?0.f:std::pow(10.f,db/20.f);}
inline float dbFromLevel(float gain){return gain<=0? -60.f:std::max(-60.f,20.f*std::log10(gain));}
constexpr double pi = 3.14159265358979323846;

// ---------------------------------------------------------------- shaper curve
struct CurvePoint {float x=0,y=0,c=0;}; // c bends the segment that starts here
struct ShaperCurve {
    static constexpr int maxPoints=32;
    int count=0;
    std::array<CurvePoint,maxPoints> p{};
    // c=0 linear; c>0 stays low longer (late rise); c<0 rises early.
    static float bend(float u,float c){return c==0?u:std::pow(u,std::exp2(3.f*c));}
    // Optional precomputed bend exponents: the audio thread evaluates the curve
    // every sample, so exp2() per segment is only worth paying once per edit.
    using Exponents=std::array<float,maxPoints>;
    Exponents exponents() const {Exponents e{};for(int i=0;i<count;++i)e[size_t(i)]=std::exp2(3.f*p[size_t(i)].c);return e;}
    float eval(float phase,const Exponents* cached=nullptr) const {
        if(count<1)return 1;
        phase=std::clamp(phase,0.f,1.f);
        if(phase<=p[0].x)return p[0].y;
        for(int i=0;i+1<count;++i){
            const auto& a=p[size_t(i)];const auto& b=p[size_t(i+1)];
            if(phase<=b.x){const float w=b.x-a.x;if(w<=0)return b.y;if(a.y==b.y)return a.y;const float u=(phase-a.x)/w;
                return a.y+(b.y-a.y)*(cached&&a.c!=0?std::pow(u,(*cached)[size_t(i)]):bend(u,a.c));}
        }
        return p[size_t(count-1)].y;
    }
    void sanitize(){
        count=std::clamp(count,2,maxPoints);
        for(int i=0;i<count;++i){auto& q=p[size_t(i)];
            if(!std::isfinite(q.x))q.x=0;if(!std::isfinite(q.y))q.y=1;if(!std::isfinite(q.c))q.c=0;
            q.x=std::clamp(q.x,0.f,1.f);q.y=std::clamp(q.y,0.f,1.f);q.c=std::clamp(q.c,-1.f,1.f);}
        for(int i=1;i<count;++i){auto v=p[size_t(i)];int j=i-1;while(j>=0&&p[size_t(j)].x>v.x){p[size_t(j+1)]=p[size_t(j)];--j;}p[size_t(j+1)]=v;}
        p[0].x=0;p[size_t(count-1)].x=1;
        for(int i=count;i<maxPoints;++i)p[size_t(i)]={};
    }
    bool operator==(const ShaperCurve& o) const {
        if(count!=o.count)return false;
        for(int i=0;i<count;++i){auto a=p[size_t(i)],b=o.p[size_t(i)];if(a.x!=b.x||a.y!=b.y||a.c!=b.c)return false;}
        return true;
    }
    bool operator!=(const ShaperCurve& o) const {return !(*this==o);}
    static ShaperCurve make(std::initializer_list<CurvePoint> list){ShaperCurve s;for(auto q:list)if(s.count<maxPoints)s.p[size_t(s.count++)]=q;s.sanitize();return s;}
};
constexpr int numCurveTemplates=6;
inline const char* curveTemplateName(int i){static const char* n[]{"PUMP","TIGHT","GATE","LONG","SWELL","OFFBEAT"};return n[std::clamp(i,0,numCurveTemplates-1)];}
inline ShaperCurve curveTemplate(int i){
    switch(std::clamp(i,0,numCurveTemplates-1)){
        case 1: return ShaperCurve::make({{0,0,0},{.03f,0,-.3f},{.28f,1,0},{1,1,0}});
        case 2: return ShaperCurve::make({{0,0,0},{.35f,0,0},{.36f,1,0},{1,1,0}});
        case 3: return ShaperCurve::make({{0,0,0},{.12f,0,.6f},{.95f,1,0},{1,1,0}});
        case 4: return ShaperCurve::make({{0,0,.8f},{1,1,0}});
        case 5: return ShaperCurve::make({{0,0,0},{.45f,0,0},{.5f,1,0},{.95f,1,0},{1,0,0}});
        default: return ShaperCurve::make({{0,0,0},{.08f,0,.4f},{.6f,1,0},{1,1,0}});
    }
}
// Shaper cycle lengths in quarter notes.
constexpr int numShaperRates=6;
inline double shaperRateBeats(int i){static const double b[]{.125,.25,.5,1,2,4};return b[std::clamp(i,0,numShaperRates-1)];}
inline const char* shaperRateName(int i){static const char* n[]{"1/32","1/16","1/8","1/4","1/2","1/1"};return n[std::clamp(i,0,numShaperRates-1)];}

struct Settings {
    float mono=130, amount=1;
    float dryGainDb=0,rumbleGainDb=-9;
    float size=.65f, decay=1.8f, body=.5f, drive=.25f, tone=0;
    float reverbHighCut=20000, characterHighCut=20000, shaperLowCut=20;
    bool fullMono=false, bypass=false, shaperHost=false;
    int shaperRate=3;
};
struct Ramp {
    float value=0, target=0, step=0; int remaining=0, length=1;
    void reset(double sr, double seconds, float initial) {length=std::max(1,int(sr*seconds)); value=target=initial; remaining=0;}
    // Non-finite values (damaged preset/state) are ignored: they would stay in
    // the recursive filters forever.
    void set(float x) {if(std::isfinite(x)&&x!=target){target=x;remaining=length;step=(target-value)/float(length);}}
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
    static double normal(double g,double k){return 1/(1+g*(g+k));}
    std::array<float,2> tick(float x,double g,double k){return tick(x,g,k,normal(g,k));}
    std::array<float,2> tick(float x,double g,double k,double n){ // n=normal(g,k), cached by callers
        const double v1=(ic1+g*(double(x)-ic2))*n;
        const double v2=ic2+g*v1;
        ic1=2*v1-ic1;ic2=2*v2-ic2;
        return {float(v2),float(double(x)-k*v1-v2)}; // low, high
    }
};
inline double prewarp(double hz,double sr){return std::tan(pi*std::clamp(hz,1.0,sr*.45)/sr);}
// Fourth-order Butterworth (24 dB/octave) as two cascaded TPT sections.
// These are true low/high-passes that keep rolling off; not shelves.
struct Filter24 {
    static constexpr double k1=1.8477590650225735,k2=0.7653668647301796;
    struct Cut {double g,n1,n2;Cut(double gain=0):g(gain),n1(SVF::normal(gain,k1)),n2(SVF::normal(gain,k2)){}};
    SVF a,b;
    float lowpass(float x,const Cut& c){return b.tick(a.tick(x,c.g,k1,c.n1)[0],c.g,k2,c.n2)[0];}
    float highpass(float x,const Cut& c){return b.tick(a.tick(x,c.g,k1,c.n1)[1],c.g,k2,c.n2)[1];}
};
// Side-only 24 dB/octave high-pass; Mid is never filtered. Only scalar gains
// follow it, so nothing after it can recreate low-frequency stereo content.
class WetMono {
    Filter24 side;
public:
    void prepare(){side={};}
    std::array<float,2> tick(float left,float right,const Filter24::Cut& g,float fullMono){
        const float mid=(left+right)*.5f;
        float s=side.highpass((left-right)*.5f,g);
        s*=1-fullMono;
        return {mid+s,mid-s};
    }
};
// Body/Drive control values, computed once per sample and shared by channels.
struct CharacterControl {
    float body=0,drive=0,gBody=1,biasBody=0,tanhBody=0,gLow=1,gHigh=1,biasDrive=0,tanhDrive=0,clipGain=1,grit=0,outScale=.3f,mix=0,parallel=0;
    bool active=false;
    static CharacterControl from(float body,float drive,float tone){
        CharacterControl k;k.body=body;k.drive=drive;k.active=body>0||drive>0;
        k.gBody=1+4*body;k.biasBody=.25f*body;k.tanhBody=std::tanh(k.biasBody);
        // Up to +36 dB into the distortion for the upper band; Tone tilts
        // the pre-distortion emphasis only while Drive is engaged.
        k.gLow=1+3*drive;k.gHigh=std::pow(10.f,(36*drive+9*tone*drive)/20);
        k.biasDrive=.3f*drive;k.tanhDrive=std::tanh(k.biasDrive);
        k.clipGain=1+3*drive;k.grit=std::max(0.f,drive-.5f)*2;
        // Never below unity small-signal gain for the bass, so Drive cannot thin it.
        k.outScale=std::max(.1f+.2f*drive,1/(1.5f*k.gLow*k.clipGain));k.mix=std::min(1.f,drive*2.5f);k.parallel=.8f*k.mix;
        return k;
    }
};
// 4x FIR-oversampled character. Only the difference (processed - clean) passes
// through the oversampling filters, so 0% Body and 0% Drive is exactly the
// clean signal delayed by 16 samples. The difference is DC-blocked.
class Character {
    static constexpr int numTaps=65,numIn=17;
    // Mirrored ring buffers: every window is contiguous, so the FIRs need no
    // wrap-around arithmetic per tap and can be vectorized. Index 0 = newest.
    std::array<float,numTaps> taps{};
    std::array<std::array<float,numIn>,4> up{};
    std::array<float,2*numTaps> hist{};std::array<float,2*numIn> input{};int ip=0,hp=0,tail=0,tailLength=1;
    SVF split,round,parallel;double gSplit=0,gRound=0,gParallel=0,nSplit=1,nRound=1,nParallel=1;
    float dcX=0,dcY=0,dcR=.999f;
    static constexpr double sq2=1.4142135623730951;
    static float dot(const float* a,const float* b,int n){
        float s[4]{};int i=0;
        for(;i+4<=n;i+=4)for(int j=0;j<4;++j)s[j]+=a[i+j]*b[i+j];
        float sum=s[0]+s[1]+s[2]+s[3];for(;i<n;++i)sum+=a[i]*b[i];return sum;
    }
    float shape(float x,const CharacterControl& k){
        const float low=split.tick(x,gSplit,sq2,nSplit)[0],high=x-low;
        // BODY: asymmetric (even-harmonic) bass saturation, rounded by a 300 Hz
        // low-pass on the added component -> thick, dense, rounded weight.
        const float sat=std::tanh(low*k.gBody+k.biasBody)-k.tanhBody;
        const float bodyDelta=round.tick(k.body*(1.1f*sat-low),gRound,sq2,nRound)[0];
        const float lowB=low+bodyDelta,clean=lowB+high;
        const float par=parallel.tick(lowB,gParallel,sq2,nParallel)[0];
        if(k.drive<=0)return clean;
        // DRIVE: heavy asymmetric clip -> cubic clipper -> rectified grit.
        const float v=lowB*k.gLow+high*k.gHigh;
        const float a=std::tanh(v+k.biasDrive)-k.tanhDrive;
        const float s=a*k.clipGain;
        const float c=s>=1?1.f:(s<=-1?-1.f:1.5f*s-.5f*s*s*s);
        // Rectified grit is zero for silent input; its DC is removed by the DC blocker.
        const float dist=(c+k.grit*.45f*std::abs(c))*k.outScale;
        // Parallel clean low keeps the bass from disappearing as Drive rises.
        return clean+k.mix*(dist-clean)+k.parallel*par;
    }
public:
    static constexpr int latency=16;
    void prepare(double sr){
        input.fill(0);hist.fill(0);ip=hp=tail=0;split={};round={};parallel={};dcX=dcY=0;
        double sum=0;
        for(int k=0;k<numTaps;++k){double t=k-32;
            double h=t==0?.225:std::sin(2*pi*.1125*t)/(pi*t);
            h*=.42-.5*std::cos(2*pi*k/64)+.08*std::cos(4*pi*k/64);
            taps[size_t(k)]=float(h);sum+=h;
        }
        for(auto& t:taps)t/=float(sum);
        for(int k=0;k<numTaps;++k)up[size_t(k%4)][size_t(k/4)]=4*taps[size_t(k)];
        gSplit=prewarp(160,sr*4);gRound=prewarp(300,sr*4);gParallel=prewarp(120,sr*4);
        nSplit=SVF::normal(gSplit,sq2);nRound=SVF::normal(gRound,sq2);nParallel=SVF::normal(gParallel,sq2);
        tailLength=int(sr*.03)+numIn;
        dcR=float(std::exp(-2*pi*8/sr));
    }
    float tick(float x,const CharacterControl& k){
        ip=ip==0?numIn-1:ip-1;input[size_t(ip)]=input[size_t(ip+numIn)]=x;
        // After Body and Drive reach 0 the stage keeps running until its filter
        // and FIR memories have rung out. Stopping at once cut them off: a click.
        if(k.active)tail=tailLength;
        float result=0;
        if(tail>0){
            for(int phase=0;phase<4;++phase){
                const float u=dot(up[size_t(phase)].data(),&input[size_t(ip)],numIn);
                hp=hp==0?numTaps-1:hp-1;hist[size_t(hp)]=hist[size_t(hp+numTaps)]=shape(u,k)-u;
                if(phase==0)result=dot(taps.data(),&hist[size_t(hp)],numTaps);
            }
            if(!k.active&&--tail==0){hist.fill(0);split={};round={};parallel={};}
        }
        const float y=result-dcX+dcR*dcY;dcX=result;dcY=std::isfinite(y)&&std::abs(y)>1e-15f?y:0;
        return input[size_t(ip+latency)]+dcY;
    }
};
// Kick onset detector: timing only, never attenuation depth. Re-arms only after
// the envelope falls, with a 90 ms refractory period, so waveform cycles and
// long kick tails cannot retrigger.
struct Detector {
    float fast=0,slow=0,peak=0;int refractory=0,hold=1;bool armed=true;
    float attack=0,release=0,average=0,peakDecay=0;
    void prepare(double sr){
        fast=slow=peak=0;refractory=0;armed=true;hold=int(sr*.09);
        attack=float(1-std::exp(-1/(sr*.001)));release=float(1-std::exp(-1/(sr*.030)));average=float(1-std::exp(-1/(sr*.070)));peakDecay=float(std::exp(-1/(sr*.5)));
    }
    bool tick(float level){
        fast+=(level>fast?attack:release)*(level-fast);
        slow+=average*(level-slow);
        peak=std::max(fast,peak*peakDecay);
        if(refractory>0)--refractory;
        if(fast<slow*1.1f || fast<peak*.22f)armed=true;
        if(armed && refractory==0 && fast>std::max(.00003f,slow*1.6f)){refractory=hold;armed=false;return true;}
        return false;
    }
};
class Engine {
    struct Line {std::vector<float> data;int pos=0;float damp=0;
        // v1.4 computed (pos - delay + size) in float. When pos - delay was a
        // tiny negative value the sum rounded to exactly size(), reading one
        // element past the buffer: garbage entered the feedback network and
        // produced loud buzzing on Size changes, even with silent input.
        // Integer/fraction indexing cannot leave [0, size).
        float read(double delay) const {
            const int n=int(data.size());
            delay=std::clamp(delay,1.0,double(n-2));
            const int whole=int(delay);const float frac=float(delay-whole);
            int a=pos-whole;if(a<0)a+=n;
            int b=a-1;if(b<0)b+=n;
            return data[size_t(a)]+frac*(data[size_t(b)]-data[size_t(a)]);
        }
        void push(float x){data[size_t(pos)]=x;pos=(pos+1)%int(data.size());}
    };
    std::array<Line,8> lines;
    static constexpr std::array<float,8> times{.0297f,.0371f,.0411f,.0437f,.0533f,.0617f,.0719f,.0793f};
    std::array<Character,2> character;
    std::array<Filter24,2> reverbCut,characterCut,shaperCut;
    std::array<Pole,2> tilt;
    WetMono mono;Detector detector;
    std::array<std::array<float,17>,2> dryDelay{};
    std::array<bool,17> triggerDelay{};int dp=0;
    double sr=48000;
    float sizeFrom=.65f,sizeTo=.65f,sizeFade=1;
    enum {Mono,Amount,DryLevel,WetLevel,Size,Decay,Body,Drive,Tone,ReverbCut,CharacterCut,ShaperCut,Full,Bypass,Count};
    std::array<Ramp,Count> sm;
    ShaperCurve curve=curveTemplate(0);ShaperCurve::Exponents exponents=curve.exponents();
    // Derived coefficients, recomputed only on samples where a control moves.
    std::array<float,Count> held{};bool stale=true;
    std::array<float,8> lineGain{};float lineScale=-1,dampCoeff=0,toneCoeff=0,toneGain=1,shaperHz=20;
    Filter24::Cut reverbHz,characterHz,shaperCutHz,monoHz;CharacterControl control;
    bool hostRequested=false,hostValid=false,hostPlaying=false;
    double rateBeats=1,blockPpq=0,bpm=120;int blockSample=0;
    float phase=1,slewed=1;
    float coefficient(float freq) const {return float(1-std::exp(-2*pi*std::min(float(sr*.45),freq)/sr));}
public:
    float inputPeak=0,outputPeak=0,duckGain=1,wetPeak=0,actualMonoHz=130,actualLowCutHz=20,shaperPhase=1;
    bool shaperHostActive=false;
    unsigned triggerCount=0;
    std::array<float,2> scopeKick{},scopeWet{};
    bool scopeTrigger=false;
    static constexpr int latency=Character::latency;
    void set(const Settings& p){
        const auto octaves=[](float x,float floor){return std::isfinite(x)?std::log2(std::max(floor,x)):x;}; // NaN reaches Ramp::set, which ignores it
        const std::array<float,Count> v{p.mono,p.amount,levelFromDb(p.dryGainDb),levelFromDb(p.rumbleGainDb),p.size,octaves(p.decay,.01f),p.body,p.drive,p.tone,
            octaves(p.reverbHighCut,1),octaves(p.characterHighCut,1),octaves(p.shaperLowCut,1),float(p.fullMono),float(p.bypass)};
        for(int i=0;i<Count;++i)sm[size_t(i)].set(v[size_t(i)]);
        hostRequested=p.shaperHost;rateBeats=shaperRateBeats(p.shaperRate);
    }
    void setCurve(const ShaperCurve& c){curve=c;curve.sanitize();exponents=curve.exponents();}
    const ShaperCurve& getCurve() const {return curve;}
    // Called once per block before tick(); ppq refers to the block's first input sample.
    void setTransport(bool valid,bool playing,double ppq,double tempo){
        hostValid=valid&&std::isfinite(ppq)&&std::isfinite(tempo)&&tempo>=20&&tempo<=400;
        // A known tempo also times the audio-triggered curve without a position.
        if(std::isfinite(tempo)&&tempo>=20&&tempo<=400)bpm=tempo;
        hostPlaying=playing;blockPpq=ppq;blockSample=0;
    }
    void prepare(double sampleRate,const Settings& p={}){
        sr=sampleRate;
        for(auto& l:lines){l.data.assign(size_t(sr*.19)+4,0);l.pos=0;l.damp=0;}
        for(auto& c:character)c.prepare(sr);
        reverbCut={};characterCut={};shaperCut={};tilt={};mono.prepare();detector.prepare(sr);dryDelay={};triggerDelay={};dp=0;
        sizeFrom=sizeTo=p.size;sizeFade=1;scopeKick={};scopeWet={};scopeTrigger=false;
        set(p);for(int i=0;i<Count;++i)sm[size_t(i)].reset(sr,i==Size?.20:.03,sm[size_t(i)].target);
        stale=true;lineScale=-1;dampCoeff=coefficient(6500);toneCoeff=coefficient(700);
        hostValid=hostPlaying=false;blockSample=0;bpm=120;
        phase=1;slewed=curve.eval(1);shaperPhase=1;shaperHostActive=false;
        inputPeak=outputPeak=wetPeak=0;duckGain=1;triggerCount=0;
    }
    // Called only after prepare; no allocations, locks, or external calls.
    std::array<float,2> tick(float left,float right){
        if(!std::isfinite(left))left=0;if(!std::isfinite(right))right=0;
        std::array<float,Count> p;for(int i=0;i<Count;++i)p[size_t(i)]=sm[size_t(i)].next();
        const auto moved=[&](int i){return stale||p[size_t(i)]!=held[size_t(i)];};
        const float level=std::max(std::abs(left),std::abs(right));
        const bool triggered=detector.tick(level);if(triggered)++triggerCount;
        const int delayed=(dp+1)%17;
        triggerDelay[size_t(dp)]=triggered;scopeTrigger=triggerDelay[size_t(delayed)];
        dryDelay[0][size_t(dp)]=left;dryDelay[1][size_t(dp)]=right;
        const float dryL=dryDelay[0][size_t(delayed)],dryR=dryDelay[1][size_t(delayed)];dp=delayed;
        std::array<float,8> v;
        // Crossfade two stationary taps over 100 ms; never move an audible tap.
        if(sizeFade>=1 && sm[Size].target!=sizeTo){sizeFrom=sizeTo;sizeTo=sm[Size].target;sizeFade=0;}
        const float fade=sizeFade*sizeFade*(3-2*sizeFade);
        const float fromScale=.55f+1.45f*sizeFrom,toScale=.55f+1.45f*sizeTo;
        const float sizeScale=fromScale+(toScale-fromScale)*fade;
        if(moved(Decay)||sizeScale!=lineScale){
            const float rate=-3*sizeScale*std::exp2(-p[Decay]);lineScale=sizeScale;
            for(size_t i=0;i<8;++i)lineGain[i]=std::pow(10.f,times[i]*rate);
        }
        for(size_t i=0;i<8;++i){float y=lines[i].read(sr*times[i]*fromScale);if(sizeFrom!=sizeTo)y+=(lines[i].read(sr*times[i]*toScale)-y)*fade;lines[i].damp+=dampCoeff*(y-lines[i].damp);if(!std::isfinite(lines[i].damp))lines[i].damp=0;v[i]=lines[i].damp;}
        sizeFade=std::min(1.f,sizeFade+float(1/(sr*.1)));
        if(sizeFade>=1)sizeFrom=sizeTo;
        // Orthogonal Hadamard feedback: unitary mixing, independent T60 per line.
        auto h=v;
        for(size_t span=1;span<8;span*=2)for(size_t b=0;b<8;b+=2*span)for(size_t j=0;j<span;++j){float a=h[b+j],c=h[b+j+span];h[b+j]=a+c;h[b+j+span]=a-c;}
        for(size_t i=0;i<8;++i){
            const float input=(i%2?right:left)*(i%3==0?-.25f:.25f)*(1-p[Bypass]);
            const float feedback=h[i]*.3535533906f*lineGain[i];
            lines[i].push(std::clamp(input+feedback,-16.f,16.f));
        }
        std::array<float,2> wet{(v[0]+v[2]-v[4]+v[6])*.5f,(v[1]-v[3]+v[5]+v[7])*.5f};
        if(moved(ReverbCut))reverbHz=prewarp(std::exp2(double(p[ReverbCut])),sr);
        if(moved(CharacterCut))characterHz=prewarp(std::exp2(double(p[CharacterCut])),sr);
        if(moved(ShaperCut)){shaperHz=std::exp2(p[ShaperCut]);shaperCutHz=prewarp(shaperHz,sr);}
        if(moved(Mono))monoHz=prewarp(p[Mono],sr);
        if(moved(Tone))toneGain=std::pow(10.f,p[Tone]*6/20);
        if(moved(Body)||moved(Drive)||moved(Tone))control=CharacterControl::from(p[Body],p[Drive],p[Tone]);
        held=p;stale=false;
        for(size_t c=0;c<2;++c){
            float x=reverbCut[c].lowpass(wet[c],reverbHz);
            x=character[c].tick(x,control);
            const float low=tilt[c].tick(x,toneCoeff);x=low/toneGain+(x-low)*toneGain;
            x=characterCut[c].lowpass(x,characterHz);
            wet[c]=shaperCut[c].highpass(x,shaperCutHz);
        }
        // Direct volume shaper: gain = (1-amount) + amount*curve. No threshold or
        // ratio; input level never sets depth. A linear slew (1.5 ms full-scale)
        // removes clicks yet still reaches an exact 0 plateau.
        shaperHostActive=hostRequested&&hostValid&&hostPlaying;
        if(shaperHostActive){const double ppqOut=blockPpq+double(blockSample-latency)/sr*bpm/60;const double ph=ppqOut/rateBeats;phase=float(ph-std::floor(ph));}
        else if(scopeTrigger)phase=0;
        else if(phase<1)phase=std::min(1.f,phase+float(1/(rateBeats*60/bpm*sr)));
        ++blockSample;
        const float step=float(1/(sr*.0015));
        slewed+=std::clamp(curve.eval(phase,&exponents)-slewed,-step,step);
        const float gain=(1-p[Amount])+p[Amount]*slewed;
        // Mono (linear) runs before the scalar shaper gain so no filter memory
        // can leak into a zero plateau: gain 0 gives an exact 0 wet output.
        wet=mono.tick(wet[0],wet[1],monoHz,p[Full]);actualMonoHz=p[Mono];
        wet[0]*=gain;wet[1]*=gain;
        duckGain=gain;shaperPhase=phase;actualLowCutHz=shaperHz;
        wetPeak=std::max(std::abs(wet[0]),std::abs(wet[1]));
        float outL=dryL*p[DryLevel]+wet[0]*p[WetLevel],outR=dryR*p[DryLevel]+wet[1]*p[WetLevel];
        outL=outL*(1-p[Bypass])+dryL*p[Bypass];outR=outR*(1-p[Bypass])+dryR*p[Bypass];
        scopeKick={dryL,dryR};
        scopeWet={wet[0]*p[WetLevel]*(1-p[Bypass]),wet[1]*p[WetLevel]*(1-p[Bypass])};
        inputPeak=level;outputPeak=std::max(std::abs(outL),std::abs(outR));
        return {outL,outR};
    }
};
}
