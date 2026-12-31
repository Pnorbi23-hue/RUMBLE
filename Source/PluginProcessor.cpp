#include "PluginProcessor.h"
#include "PluginEditor.h"
using namespace juce;
namespace {
NormalisableRange<float> logRange(float lo,float hi){
    return NormalisableRange<float>(lo,hi,[](float a,float b,float t){return a*std::pow(b/a,t);},[](float a,float b,float v){return std::log(v/a)/std::log(b/a);});
}
// Exact unity-gain pivot through host normalization (continuous dB mapping).
NormalisableRange<float> gainRange(float lo,float hi){
    return NormalisableRange<float>(lo,hi,
        [](float a,float b,float t){const float unity=-a/(b-a);return t<=unity?a*(1-t/unity):b*(t-unity)/(1-unity);},
        [](float a,float b,float v){const float unity=-a/(b-a);return v<=0?unity*(1-v/a):unity+(1-unity)*v/b;});
}
float parseHz(const String& s){float v=s.retainCharacters("0123456789.-").getFloatValue();if(s.containsIgnoreCase("k"))v*=1000;return v;}
struct Program {const char* name;float size,decay,reverbHighCut,body,drive,tone,characterHighCut,mono,amount,shaperLowCut,dryGain,rumbleGain;int rate,curve;};
const std::array<Program,6> programs{{
    {"INIT - Rolling",   .65f,1.8f,20000,.5f, .25f, 0,   20000,130,1, 20, 0,-9, 3,0},
    {"Tight Warehouse",  .3f, .65f,9000, .45f,.2f, -.15f,8000, 130,1, 40, 0,-10,3,1},
    {"Deep Tunnel",      .8f, 3.5f,6000, .75f,.15f,-.4f, 5000, 150,1, 25, 0,-8, 3,3},
    {"Long Industrial",  .95f,7,   12000,.6f, .7f,  .2f, 12000,130,1, 30, 0,-10,3,0},
    {"Schranz Grinder",  .55f,2.4f,20000,.85f,1,    .45f,9000, 160,1, 35, 0,-12,2,1},
    {"Peak Pump",        .7f, 2.2f,14000,.7f, .4f,  0,   16000,130,1, 20, 0,-9, 3,0}}};
}
AudioProcessorValueTreeState::ParameterLayout RumbleProcessor::layout(){
    AudioProcessorValueTreeState::ParameterLayout p;
    auto add=[&](const char* id,const char* name,NormalisableRange<float> range,float def){
        auto text=[key=String(id)](float v,int){
            if(key=="dryGain"||key=="rumbleGain")return v<=-60?String("MUTE"):String(int(std::lround(v)))+" dB";
            if(key=="mono"||key=="duckFreq"||key=="reverbHighCut"||key=="characterHighCut"||key=="shaperLowCut")return String(int(std::lround(v)))+" Hz";
            if(key=="recovery")return String(int(std::lround(v)))+" ms";
            if(key=="decay")return String(v,2)+" s";
            if(key=="tone")return std::abs(v)<.005?String("NEUTRAL"):String(int(std::lround(v*100)))+"%";
            if(key=="filter")return std::abs(v)<.005?String("OFF"):String(int(std::lround(v*100)))+"%";
            return String(int(std::lround(v*100)))+"%";
        };
        auto parse=[key=String(id)](const String& s){
            if(key=="dryGain"||key=="rumbleGain")return s.containsIgnoreCase("mute")?-60.f:s.getFloatValue();
            if(s.containsIgnoreCase("neutral")||s.containsIgnoreCase("off"))return 0.f;
            if(key=="mono"||key=="duckFreq"||key=="reverbHighCut"||key=="characterHighCut"||key=="shaperLowCut")return parseHz(s);
            if(key=="recovery"||key=="decay")return s.getFloatValue();
            return s.getFloatValue()/100;
        };
        p.add(std::make_unique<AudioParameterFloat>(ParameterID{id,1},name,range,def,AudioParameterFloatAttributes{}.withStringFromValueFunction(text).withValueFromStringFunction(parse)));
    };
    // Original order and ranges are preserved for host identity/automation.
    add("mono","Mono Below",logRange(20,250),130);
    add("duckFreq","Legacy Duck Below (inactive)",logRange(20,20000),250);
    add("amount","Shaper Amount",NormalisableRange<float>(0,1),1);
    add("recovery","Legacy Recovery (inactive)",logRange(30,1500),180);
    add("mix","Legacy Dry Wet (inactive)",NormalisableRange<float>(0,1),.35f);
    add("size","Size",NormalisableRange<float>(0,1),.65f);
    add("decay","Decay",logRange(.15f,12),1.8f);
    add("drive","Drive",NormalisableRange<float>(0,1),.25f);
    add("tone","Tone",NormalisableRange<float>(-1,1),0);
    add("filter","Legacy Filter (inactive)",NormalisableRange<float>(-1,1),0);
    p.add(std::make_unique<AudioParameterBool>(ParameterID{"fullMono",1},"Full Mono",false));
    p.add(std::make_unique<AudioParameterBool>(ParameterID{"bypass",1},"Bypass",false));
    add("dryGain","Dry Gain",gainRange(-60,6),0);
    add("rumbleGain","Rumble Gain",gainRange(-60,6),-9);
    // v1.5 additions.
    add("body","Body",NormalisableRange<float>(0,1),.5f);
    add("reverbHighCut","Reverb High Cut",logRange(100,20000),20000);
    add("characterHighCut","Character High Cut",logRange(100,20000),20000);
    add("shaperLowCut","Shaper Low Cut",logRange(20,1000),20);
    StringArray rates;for(int i=0;i<rumble::numShaperRates;++i)rates.add(rumble::shaperRateName(i));
    p.add(std::make_unique<AudioParameterChoice>(ParameterID{"shaperMode",1},"Shaper Trigger",StringArray{"AUDIO TRIGGER","HOST SYNC"},0));
    p.add(std::make_unique<AudioParameterChoice>(ParameterID{"shaperRate",1},"Shaper Cycle",rates,3));
    return p;
}
RumbleProcessor::RumbleProcessor():AudioProcessor(BusesProperties().withInput("Input",AudioChannelSet::stereo(),true).withOutput("Output",AudioChannelSet::stereo(),true)),state(*this,nullptr,"RUMBLE",layout()){
    for(size_t i=0;i<parameterIDs.size();++i)parameterValues[i]=state.getRawParameterValue(parameterIDs[i]);
    curveExchange.write(editCurve);
    markPresetClean();
}
bool RumbleProcessor::isBusesLayoutSupported(const BusesLayout& l)const{
    auto in=l.getMainInputChannelSet(),out=l.getMainOutputChannelSet();
    return (in==AudioChannelSet::mono()||in==AudioChannelSet::stereo())&&(out==AudioChannelSet::stereo()||out==in);
}
rumble::Settings RumbleProcessor::settings()const{
    // Called on the audio thread: cached pointers, no lookups by name.
    enum {size,decay,reverbHighCut,body,drive,tone,characterHighCut,mono,fullMono,shaperMode,shaperRate,amount,shaperLowCut,dryGain,rumbleGain,bypass,count};
    static_assert(count==parameterIDs.size());
    auto v=[this](int i){return parameterValues[size_t(i)]->load(std::memory_order_relaxed);};
    rumble::Settings p;
    p.mono=v(mono);p.amount=v(amount);p.dryGainDb=v(dryGain);p.rumbleGainDb=v(rumbleGain);p.size=v(size);p.decay=v(decay);
    p.body=v(body);p.drive=v(drive);p.tone=v(tone);p.reverbHighCut=v(reverbHighCut);p.characterHighCut=v(characterHighCut);p.shaperLowCut=v(shaperLowCut);
    p.fullMono=v(fullMono)>.5f;p.bypass=v(bypass)>.5f;p.shaperHost=v(shaperMode)>.5f;p.shaperRate=std::clamp(int(std::lround(v(shaperRate))),0,rumble::numShaperRates-1);
    return p;
}
void RumbleProcessor::setShaperCurve(const rumble::ShaperCurve& c){
    auto clean=c;clean.sanitize();
    {const ScopedLock lock(curveLock);if(clean==editCurve)return;editCurve=clean;curveExchange.write(clean);}
    curveRevision.fetch_add(1);
}
rumble::ShaperCurve RumbleProcessor::getShaperCurve()const{const ScopedLock lock(curveLock);return editCurve;}
void RumbleProcessor::prepareToPlay(double sr,int){
    scopeRate=sr;scopeSample=0;++scopeEpoch;hadSync=false;
    curveExchange.read(audioCurve);engine.setCurve(audioCurve);
    resetPending.store(false);engine.prepare(sr,settings());setLatencySamples(rumble::Engine::latency);
}
void RumbleProcessor::processBlock(AudioBuffer<float>& b,MidiBuffer&){process(b,false);}
void RumbleProcessor::processBlockBypassed(AudioBuffer<float>& b,MidiBuffer&){process(b,true);}
void RumbleProcessor::process(AudioBuffer<float>& b,bool hostBypass){
    ScopedNoDenormals guard;auto p=settings();p.bypass=p.bypass||hostBypass;
    // Same size as in prepareToPlay, so this clears without allocating.
    if(resetPending.exchange(false))engine.prepare(scopeRate,p);
    engine.set(p);
    if(curveExchange.read(audioCurve))engine.setCurve(audioCurve);
    auto* l=b.getWritePointer(0);auto* r=b.getNumChannels()>1?b.getWritePointer(1):nullptr;
    bool monoInput=getTotalNumInputChannels()==1;float in=0,out=0,wet=0,red=1;
    double bpm=double(hostBpm.load()),ppq=0,bar=4,barStart=std::numeric_limits<double>::quiet_NaN();bool sync=false,running=false;
    if(auto* host=getPlayHead())if(auto pos=host->getPosition()){
        auto tempo=pos->getBpm();auto beat=pos->getPpqPosition();
        const bool tempoValid=tempo&&std::isfinite(*tempo)&&*tempo>=20&&*tempo<=400;
        if(tempoValid)bpm=*tempo; // else keep the last known tempo (120 at first)
        sync=tempoValid&&beat&&std::isfinite(*beat);
        if(sync){ppq=*beat;running=pos->getIsPlaying();}
        if(auto start=pos->getPpqPositionOfLastBarStart())barStart=*start;
        if(auto sig=pos->getTimeSignature())if(sig->denominator>0&&sig->numerator>0)bar=4.0*sig->numerator/sig->denominator;
    }
    engine.setTransport(sync,running,ppq,bpm);
    const double expected=lastPPQ+(lastPlaying?lastBlock/scopeRate*lastBpm/60:0);
    bool changed=sync!=hadSync||(sync&&(std::abs(bpm-lastBpm)>.001||bar!=lastBar||running!=lastPlaying||std::abs(ppq-expected)>.01));
    lastPPQ=ppq;lastBpm=bpm;lastBar=bar;lastBlock=b.getNumSamples();hadSync=sync;lastPlaying=running;
    for(int i=0;i<b.getNumSamples();++i){
        auto y=engine.tick(l[i],monoInput||r==nullptr?l[i]:r[i]);
        l[i]=r?y[0]:(y[0]+y[1])*.5f;if(r)r[i]=y[1];
        in=std::max(in,engine.inputPeak);out=std::max(out,std::max(std::abs(l[i]),r?std::abs(r[i]):0.f));wet=std::max(wet,engine.wetPeak);red=std::min(red,engine.duckGain);
        rumble::ScopeFrame f;f.sample=scopeSample++;f.epoch=scopeEpoch;f.rate=float(scopeRate);f.bpm=float(bpm);f.barBeats=float(bar);
        f.barStart=barStart;f.ppq=ppq+(running?(i-rumble::Engine::latency)/scopeRate*bpm/60:0);
        f.kickL=engine.scopeKick[0];f.kickR=engine.scopeKick[1];f.wetL=engine.scopeWet[0];f.wetR=engine.scopeWet[1];
        if(!r){f.wetL=f.wetR=(f.wetL+f.wetR)*.5f;}
        f.duck=engine.duckGain;f.duckHz=engine.actualLowCutHz;
        f.flags=(engine.scopeTrigger?rumble::onset:0)|(sync?rumble::synced:0)|(running?rumble::playing:0)|((changed&&i==0)?rumble::discontinuity:0);
        scope.push(f);
    }
    if(in>=1)inputClip.store(true);if(out>=1)outputClip.store(true);
    for(int c=2;c<b.getNumChannels();++c)b.clear(c,0,b.getNumSamples());
    // Peaks accumulate until the editor collects them; storing only the latest
    // block would hide every peak that falls between two GUI refreshes.
    if(in>inMeter.load())inMeter.store(in);if(out>outMeter.load())outMeter.store(out);wetMeter.store(wet);reduction.store(red);actualMonoHz.store(engine.actualMonoHz);
    shaperPhase.store(engine.shaperPhase);shaperHostActive.store(engine.shaperHostActive);hostPlaying.store(running);hostSynced.store(sync);hostBpm.store(float(bpm));
}
int RumbleProcessor::getNumPrograms(){return int(programs.size());}
const String RumbleProcessor::getProgramName(int i){return programs[size_t(std::clamp(i,0,int(programs.size())-1))].name;}
void RumbleProcessor::setCurrentProgram(int i){
    i=std::clamp(i,0,int(programs.size())-1);currentProgram=i;const auto& pr=programs[size_t(i)];
    const std::vector<std::pair<const char*,float>> values{{"size",pr.size},{"decay",pr.decay},{"reverbHighCut",pr.reverbHighCut},{"body",pr.body},{"drive",pr.drive},{"tone",pr.tone},
        {"characterHighCut",pr.characterHighCut},{"mono",pr.mono},{"fullMono",0},{"shaperMode",0},{"shaperRate",float(pr.rate)},{"amount",pr.amount},{"shaperLowCut",pr.shaperLowCut},
        {"dryGain",pr.dryGain},{"rumbleGain",pr.rumbleGain}};
    for(auto [id,value]:values){auto* p=state.getParameter(id);p->beginChangeGesture();p->setValueNotifyingHost(p->convertTo0to1(value));p->endChangeGesture();}
    setShaperCurve(rumble::curveTemplate(pr.curve));
    markPresetClean();presetRevision.fetch_add(1);
}
namespace {
void writeCurve(ValueTree& tree,const rumble::ShaperCurve& c){
    auto old=tree.getChildWithName("SHAPERCURVE");if(old.isValid())tree.removeChild(old,nullptr);
    ValueTree node("SHAPERCURVE");
    for(int i=0;i<c.count;++i){ValueTree pt("POINT");pt.setProperty("x",c.p[size_t(i)].x,nullptr);pt.setProperty("y",c.p[size_t(i)].y,nullptr);pt.setProperty("c",c.p[size_t(i)].c,nullptr);node.addChild(pt,-1,nullptr);}
    tree.addChild(node,-1,nullptr);
}
bool readCurve(const ValueTree& tree,rumble::ShaperCurve& c){
    auto node=tree.getChildWithName("SHAPERCURVE");if(!node.isValid()||node.getNumChildren()<2)return false;
    c={};for(auto pt:node){if(c.count>=rumble::ShaperCurve::maxPoints)break;c.p[size_t(c.count++)]={float(pt.getProperty("x",0.f)),float(pt.getProperty("y",1.f)),float(pt.getProperty("c",0.f))};}
    c.sanitize();return true;
}
}
void RumbleProcessor::getStateInformation(MemoryBlock& b){
    auto tree=state.copyState();
    tree.setProperty("program",currentProgram.load(),nullptr);tree.setProperty("mixerVersion",2,nullptr);tree.setProperty("stateVersion",stateVersion,nullptr);
    for(size_t i=0;i<parameterIDs.size();++i)tree.setProperty(String("ref_")+parameterIDs[i],presetReference[i].load(),nullptr);
    writeCurve(tree,getShaperCurve());
    auto xml=tree.createXml();copyXmlToBinary(*xml,b);
}
void RumbleProcessor::setStateInformation(const void* d,int n){
    auto xml=getXmlFromBinary(d,n);if(!xml||!xml->hasTagName(state.state.getType()))return;
    auto tree=ValueTree::fromXml(*xml);
    auto param=[&](const char* id){return tree.getChildWithProperty("id",id);};
    auto valueOf=[&](const char* id,float fallback){auto c=param(id);return c.isValid()?float(c.getProperty("value",fallback)):fallback;};
    auto put=[&](const char* id,float value){auto c=param(id);if(!c.isValid()){c=ValueTree("PARAM");c.setProperty("id",id,nullptr);tree.addChild(c,-1,nullptr);}c.setProperty("value",value,nullptr);};
    // 1.2 migration: static Dry/Wet mix becomes equivalent independent levels.
    if(!param("dryGain").isValid()||!param("rumbleGain").isValid()){
        const float mix=std::clamp(valueOf("mix",.35f),0.f,1.f);
        if(!param("dryGain").isValid())put("dryGain",rumble::dbFromLevel(1-mix));
        if(!param("rumbleGain").isValid())put("rumbleGain",rumble::dbFromLevel(mix));
    }
    // 1.5 migration (deliberate): pre-1.5 "Drive" was gentle bass weight -> Body;
    // the new aggressive Drive starts at 0. A pre-1.5 low-pass Filter setting
    // becomes the Character High Cut; a pre-1.5 high-pass setting has no
    // equivalent and is dropped. Duck Below (low-band ducking) and Recovery are
    // retired: the curve defines the return and the whole wet branch is shaped.
    if(int(tree.getProperty("stateVersion",0))<3){
        put("body",std::clamp(valueOf("drive",.35f),0.f,1.f));put("drive",0);
        const float f=valueOf("filter",0);
        put("characterHighCut",f<-.005f?std::clamp(20000*std::pow(40.f/20000,-f),100.f,20000.f):20000.f);
        put("reverbHighCut",20000);put("shaperLowCut",20);put("shaperMode",0);put("shaperRate",3);
        tree.removeProperty("ref_body",nullptr);
    }
    tree.setProperty("mixerVersion",2,nullptr);tree.setProperty("stateVersion",stateVersion,nullptr);
    rumble::ShaperCurve curve;if(!readCurve(tree,curve))curve=rumble::curveTemplate(0);
    auto curveNode=tree.getChildWithName("SHAPERCURVE");if(curveNode.isValid())tree.removeChild(curveNode,nullptr);
    const int programCount=int(programs.size());
    currentProgram=std::clamp(int(tree.getProperty("program",0)),0,programCount-1);
    state.replaceState(tree);setShaperCurve(curve);
    for(size_t i=0;i<parameterIDs.size();++i)presetReference[i].store(float(tree.getProperty(String("ref_")+parameterIDs[i],state.getRawParameterValue(parameterIDs[i])->load())));
    {const ScopedLock lock(curveLock);presetCurve=editCurve;}
    presetRevision.fetch_add(1);
}
AudioProcessorEditor* RumbleProcessor::createEditor(){return new RumbleEditor(*this);}
AudioProcessor* JUCE_CALLTYPE createPluginFilter(){return new RumbleProcessor;}
