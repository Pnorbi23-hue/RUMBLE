#include "../Source/BuildVersion.h"
#include "../Source/PluginProcessor.h"
#include "../Source/PluginEditor.h"
#include <iostream>
#include <cstdlib>
void check(bool ok,const char* name){if(!ok){std::cerr<<"FAIL: "<<name<<'\n';std::exit(1);}std::cout<<"PASS "<<name<<'\n';}
struct TestTransport : juce::AudioPlayHead {
 double bpm=120,ppq=0,barStart=0;bool running=true,available=true;int numerator=4,denominator=4;
 juce::Optional<PositionInfo> getPosition() const override {if(!available)return {};PositionInfo p;p.setBpm(bpm);p.setPpqPosition(ppq);p.setPpqPositionOfLastBarStart(barStart);p.setTimeSignature(TimeSignature{numerator,denominator});p.setIsPlaying(running);return p;}
};
static float kickAt(int64_t n){float t=float(n%24000)/48000;return .75f*std::sin(float(2*rumble::pi)*(52*t+1.8f*(1-std::exp(-t*60))))*std::exp(-t/.12f);}
static void setParam(RumbleProcessor& p,const char* id,float value){auto* q=p.state.getParameter(id);q->setValueNotifyingHost(q->convertTo0to1(value));}
static float raw(RumbleProcessor& p,const char* id){return p.state.getRawParameterValue(id)->load();}
static std::vector<float> render(RumbleProcessor& p,int block,int length){
 juce::AudioBuffer<float> buffer(2,block);juce::MidiBuffer midi;std::vector<float> out(static_cast<size_t>(length));int n=0;
 while(n<length){int count=std::min(block,length-n);buffer.setSize(2,count,false,false,true);for(int j=0;j<count;++j){float x=kickAt(n+j);buffer.setSample(0,j,x);buffer.setSample(1,j,x*.8f);}p.processBlock(buffer,midi);for(int j=0;j<count;++j)out[size_t(n+j)]=buffer.getSample(0,j);n+=count;}
 return out;
}
int main(int argc,char** argv){
 juce::ScopedJuceInitialiser_GUI init;juce::MidiBuffer midi;
 RumbleProcessor a,b;
 check(a.getName()==RUMBLE_DISPLAY_NAME&&juce::String(RUMBLE_VERSION)=="1.5.1","host-visible name includes version 1.5.1");
 check(juce::String(JucePlugin_VersionString)==RUMBLE_VERSION,"compiled plugin version matches VERSION");
 // Formatting: whole numbers everywhere except Decay.
 for(auto id:{"amount","size","drive","body"}){auto* q=a.state.getParameter(id);check(q->getText(q->convertTo0to1(.3534f),100)=="35%","whole-number percentage readout");}
 for(auto id:{"mono","reverbHighCut","characterHighCut","shaperLowCut"}){auto* q=a.state.getParameter(id);check(q->getText(q->convertTo0to1(130.4f),100)=="130 Hz","whole-number Hz readout");}
 {auto* q=a.state.getParameter("decay");check(q->getText(q->convertTo0to1(1.8f),100)=="1.80 s","Decay keeps two decimals");}
 for(auto id:{"dryGain","rumbleGain"}){auto* q=a.state.getParameter(id);check(q->getText(q->convertTo0to1(-6.3f),100)=="-6 dB"&&q->getText(0,100)=="MUTE","integer gain text and explicit mute");}
 // Ranges and defaults.
 auto* mono=a.state.getParameter("mono");check(mono->convertFrom0to1(0)==20&&mono->convertFrom0to1(1)==250&&std::abs(mono->convertFrom0to1(mono->getDefaultValue())-130)<.01f,"Mono 20-250 Hz, default 130 Hz");
 auto* low=a.state.getParameter("shaperLowCut");check(low->convertFrom0to1(0)==20&&std::abs(low->convertFrom0to1(1)-1000)<.01f&&std::abs(low->convertFrom0to1(.5f)-std::sqrt(20.f*1000.f))<.1f,"Shaper low cut 20-1000 Hz, logarithmic");
 for(auto id:{"reverbHighCut","characterHighCut"}){auto* q=a.state.getParameter(id);check(std::abs(q->convertFrom0to1(.5f)-std::sqrt(100.f*20000.f))<.5f,"high cuts use logarithmic mapping");}
 auto* amount=a.state.getParameter("amount");check(amount->convertFrom0to1(amount->getDefaultValue())==1&&raw(a,"amount")==1,"Amount defaults to 100% on a fresh instance");
 a.setCurrentProgram(0);check(raw(a,"amount")==1,"factory default state uses 100% Amount");
 setParam(a,"mono",130.375f);check(std::abs(a.settings().mono-130.375f)<.001f,"integer display does not quantize internal values");
 // Old sessions: v0.1.0 fixture (Drive 40%, Deep Tunnel, Decay 3.5 s).
 juce::MemoryBlock legacy;auto legacyFile=juce::File::getSpecialLocation(juce::File::currentExecutableFile).getParentDirectory().getChildFile("legacy-v0.1.0.rumblepreset");
 check(legacyFile.loadFileAsData(legacy),"load actual old-binary preset fixture");
 a.setStateInformation(legacy.getData(),int(legacy.getSize()));
 check(std::abs(a.settings().mono-130)<.001f&&std::abs(a.settings().decay-3.5f)<1e-5f&&a.getCurrentProgram()==2,"v0.1.0 state loads with original IDs and values");
 check(std::abs(a.settings().body-.4f)<1e-5f&&a.settings().drive==0,"pre-1.5 gentle Drive migrates to Body; new aggressive Drive starts at 0");
 check(std::abs(rumble::levelFromDb(a.settings().dryGainDb)-.55f)<1e-6&&std::abs(rumble::levelFromDb(a.settings().rumbleGainDb)-.45f)<1e-6,"old saved mix migrates to independent dry and rumble levels");
 check(a.settings().shaperLowCut==20&&!a.settings().shaperHost&&a.settings().reverbHighCut==20000&&a.settings().shaperRate==3,"new 1.5 parameters get deliberate values on old sessions");
 {float oldFilter=0;auto xml=juce::AudioProcessor::getXmlFromBinary(legacy.getData(),int(legacy.getSize()));for(auto* child:xml->getChildIterator())if(child->getStringAttribute("id")=="filter")oldFilter=float(child->getDoubleAttribute("value"));
  const float expected=oldFilter<-.005f?20000*std::pow(40.f/20000,-oldFilter):20000;check(std::abs(a.settings().characterHighCut-expected)<.5f,"fixture's old Filter migrates deliberately to Character High Cut");
  std::cout<<"  fixture old Filter "<<oldFilter<<" -> Character High Cut "<<a.settings().characterHighCut<<" Hz\n";}
 check(a.getShaperCurve()==rumble::curveTemplate(0),"old sessions get the default shaper curve");
 for(float f:{-.5f,.5f}){
  auto xml=juce::AudioProcessor::getXmlFromBinary(legacy.getData(),int(legacy.getSize()));
  for(auto* child:xml->getChildIterator())if(child->getStringAttribute("id")=="filter")child->setAttribute("value",f);
  juce::MemoryBlock old;juce::AudioProcessor::copyXmlToBinary(*xml,old);b.setStateInformation(old.getData(),int(old.getSize()));
  const float expected=f<0?20000*std::pow(40.f/20000,.5f):20000;
  check(std::abs(b.settings().characterHighCut-expected)<.5f,f<0?"old low-pass Filter migrates to Character High Cut":"old high-pass Filter (no equivalent) is dropped safely");
 }
 // Retired controls do not affect processing.
 {RumbleProcessor x,y;for(auto* p:{&x,&y}){p->setCurrentProgram(0);p->prepareToPlay(48000,256);}
  setParam(x,"recovery",30);setParam(y,"recovery",1500);setParam(x,"duckFreq",20);setParam(y,"duckFreq",20000);setParam(x,"filter",-1);setParam(y,"filter",1);setParam(x,"mix",0);setParam(y,"mix",1);
  check(render(x,256,48000)==render(y,256,48000),"Recovery, Duck Below, old Filter and Mix are inactive (bit-identical audio)");}
 // Curve persistence + all parameters + program survive state roundtrip.
 {auto custom=rumble::ShaperCurve::make({{0,.2f,.5f},{.3f,0,0},{.31f,.9f,-.4f},{.7f,1,.2f},{1,.5f,0}});
  a.setCurrentProgram(3);a.setShaperCurve(custom);
  for(size_t i=0;i<parameterIDs.size();++i){auto* q=a.state.getParameter(parameterIDs[i]);q->setValueNotifyingHost(.173f+float(i)*.041f);}
  juce::MemoryBlock memory;a.getStateInformation(memory);RumbleProcessor c;c.setStateInformation(memory.getData(),int(memory.getSize()));
  bool restored=true;for(auto id:parameterIDs)restored=restored&&raw(a,id)==raw(c,id);
  check(restored&&a.getCurrentProgram()==c.getCurrentProgram(),"all parameters and program survive binary state roundtrip");
  check(c.getShaperCurve()==a.getShaperCurve()&&c.getShaperCurve().count==5,"custom shaper curve (points + curvature) persists in session/preset state");}
 // Curve edits reach the audio thread: an all-zero curve at 100% mutes the rumble.
 {RumbleProcessor p;p.setCurrentProgram(0);setParam(p,"dryGain",-60);setParam(p,"rumbleGain",0);p.prepareToPlay(48000,512);
  auto loud=render(p,512,24000);double e1=0;for(auto v:loud)e1+=v*v;
  p.setShaperCurve(rumble::ShaperCurve::make({{0,0,0},{1,0,0}}));auto silent=render(p,512,48000);bool zero=true;for(size_t i=4800;i<silent.size();++i)zero=zero&&silent[i]==0;
  check(e1>1e-4&&zero,"edited curve reaches DSP lock-free; zero curve at 100% fully mutes the rumble");}
 // Audio basics.
 juce::AudioProcessor::BusesLayout layout;layout.inputBuses.add(juce::AudioChannelSet::mono());layout.outputBuses.add(juce::AudioChannelSet::stereo());check(a.isBusesLayoutSupported(layout),"mono to stereo layout");
 layout.outputBuses.set(0,juce::AudioChannelSet::mono());check(a.isBusesLayoutSupported(layout),"mono to mono layout");
 for(double rate:{44100.,48000.,96000.}){RumbleProcessor x,y;x.setCurrentProgram(0);y.setCurrentProgram(0);x.prepareToPlay(rate,32);y.prepareToPlay(rate,511);check(render(x,32,int(rate))==render(y,511,int(rate)),"block-size invariant audio: 32 vs 511 samples");}
 check(a.getLatencySamples()==16||(a.prepareToPlay(48000,512),a.getLatencySamples()==16),"host reports 16 samples latency");
 {RumbleProcessor p;setParam(p,"dryGain",0);p.state.getParameter("rumbleGain")->setValueNotifyingHost(0);p.prepareToPlay(48000,512);juce::AudioBuffer<float> buf(2,512);buf.clear();buf.setSample(0,0,.7f);buf.setSample(1,0,-.4f);p.processBlock(buf,midi);
  check(buf.getSample(0,16)==.7f&&buf.getSample(1,16)==-.4f,"processor dry path transparency");
  p.state.getParameter("bypass")->setValueNotifyingHost(1);p.prepareToPlay(48000,512);buf.clear();buf.setSample(0,0,.7f);p.processBlock(buf,midi);check(buf.getSample(0,16)==.7f,"bypass returns latency-compensated dry signal");}
 for(double rate:{44100.,96000.})for(int channels:{1,2})for(int block:{1,127,1024}){
  RumbleProcessor p;juce::AudioProcessor::BusesLayout l;l.inputBuses.add(channels==1?juce::AudioChannelSet::mono():juce::AudioChannelSet::stereo());l.outputBuses.add(l.inputBuses[0]);check(p.setBusesLayout(l),"mono/stereo test layout accepted");p.prepareToPlay(rate,block);
  juce::AudioBuffer<float> data(channels,block);data.clear();data.setSample(0,0,.5f);p.processBlock(data,midi);rumble::ScopeFrame frame;int count=0;while(p.scope.pop(frame)){++count;if(!(frame.rate==rate&&std::isfinite(frame.wetL)))check(false,"runtime sample rate and finite scope");}check(count==block,"every audio sample captured across rates, channels and block sizes");
 }
 {RumbleProcessor p;TestTransport clock;p.setPlayHead(&clock);p.prepareToPlay(48000,512);juce::AudioBuffer<float> data(2,512);data.clear();p.processBlock(data,midi);rumble::ScopeFrame frame;check(p.scope.pop(frame)&&std::abs(frame.ppq+16.0/24000)<1e-12,"host timeline compensates algorithmic latency");while(p.scope.pop(frame)){}
  clock.ppq=5;clock.barStart=3;clock.bpm=90;clock.numerator=3;p.processBlock(data,midi);check(p.scope.pop(frame)&&(frame.flags&rumble::discontinuity)&&frame.bpm==90&&frame.barBeats==3&&frame.barStart==3,"tempo, seek, time signature and bar origin reach scope");while(p.scope.pop(frame)){}
  clock.running=false;p.processBlock(data,midi);check(p.scope.pop(frame)&&!(frame.flags&rumble::playing),"transport stop reaches scope");while(p.scope.pop(frame)){}
  clock.available=false;p.processBlock(data,midi);check(p.scope.pop(frame)&&!(frame.flags&rumble::synced),"missing host position is explicit");p.setPlayHead(nullptr);}
 // Host-sync shaping through the processor: playhead PPQ drives the curve.
 {RumbleProcessor p;TestTransport clock;p.setPlayHead(&clock);p.setCurrentProgram(0);setParam(p,"shaperMode",1);setParam(p,"dryGain",-60);setParam(p,"rumbleGain",0);p.setShaperCurve(rumble::curveTemplate(2));p.prepareToPlay(48000,480);
  juce::AudioBuffer<float> buf(2,480);int muted=0;
  for(int block=0;block<300;++block){clock.ppq=block*480/24000.0;for(int j=0;j<480;++j){float x=kickAt(block*480+j);buf.setSample(0,j,x);buf.setSample(1,j,x);}p.processBlock(buf,midi);
   for(int j=0;j<480;++j){double ppq=clock.ppq+(j-16)/24000.0;double ph=ppq-std::floor(ppq);if(block>50&&ph>.01&&ph<.34){if(buf.getSample(0,j)!=0)check(false,"host sync zero plateau via processor");++muted;}}}
  check(muted>10000&&p.shaperHostActive.load(),"host sync shaping follows host PPQ with exact zero plateaus");p.setPlayHead(nullptr);}
 // 1.5.1 review regressions.
 {RumbleProcessor p;p.prepareToPlay(48000,64);juce::AudioBuffer<float> x(2,64);x.clear();x.setSample(0,3,.7f);p.processBlock(x,midi);for(int i=0;i<20;++i){x.clear();p.processBlock(x,midi);}
  check(std::abs(p.inMeter.load()-.7f)<1e-6f&&p.outMeter.load()>=.7f,"meter peak survives later quiet blocks until the GUI reads it");
  setParam(p,"dryGain",-60);setParam(p,"rumbleGain",0);setParam(p,"amount",0);render(p,64,24000);x.clear();p.processBlock(x,midi);const bool ringing=x.getMagnitude(0,64)>0;
  p.reset();bool silent=true;for(int i=0;i<200;++i){x.clear();p.processBlock(x,midi);silent=silent&&x.getMagnitude(0,64)==0;}check(ringing&&silent,"host reset clears the old reverb tail");}
 {RumbleProcessor p;TestTransport clock;clock.bpm=90;p.setPlayHead(&clock);p.prepareToPlay(48000,64);juce::AudioBuffer<float> x(2,64);x.clear();p.processBlock(x,midi);clock.available=false;p.processBlock(x,midi);
  check(p.hostBpm.load()==90,"tempo dropout keeps the last known tempo for curve and display");p.setPlayHead(nullptr);}
 {RumbleProcessor p;check(!p.shaperCurveModified(),"fresh curve is unmodified");p.setShaperCurve(rumble::curveTemplate(2));check(p.shaperCurveModified(),"curve edit marks the preset modified");
  juce::MemoryBlock m;p.getStateInformation(m);RumbleProcessor q;q.setStateInformation(m.getData(),int(m.getSize()));check(!q.shaperCurveModified(),"loaded curve is the preset reference");}
 // Editor lifetime and visualization consumption must be audio-transparent.
 {RumbleProcessor withGUI,withoutGUI;withGUI.prepareToPlay(48000,127);withoutGUI.prepareToPlay(48000,127);
  std::unique_ptr<juce::AudioProcessorEditor> display(withGUI.createEditor());juce::AudioBuffer<float> x(2,127),y(2,127);
  for(int block=0;block<160;++block){
   if(block==30)display->setSize(1020,612);if(block==60)display.reset();if(block==90)display.reset(withGUI.createEditor());if(block==120)display->setSize(1800,1080);
   for(int i=0;i<127;++i){float v=.2f*std::sin(float(block*127+i)*.03f);x.setSample(0,i,v);x.setSample(1,i,-v*.6f);}y.makeCopyOf(x);withGUI.processBlock(x,midi);withoutGUI.processBlock(y,midi);
   bool equal=true;for(int c=0;c<2;++c)for(int i=0;i<127;++i)equal&=x.getSample(c,i)==y.getSample(c,i);if(!equal)check(false,"editor open/close/resize leaves audio bit-identical");
   if(display)dynamic_cast<RumbleEditor*>(display.get())->refreshDisplay();}
  check(true,"editor open/close/resize leaves audio bit-identical");}
 // Real editor: controls, attachments, automation, mode-dependent scope.
 a.setCurrentProgram(0);a.prepareToPlay(48000,512);juce::AudioBuffer<float> buf(2,512);buf.clear();a.processBlock(buf,midi);
 auto editor=std::unique_ptr<juce::AudioProcessorEditor>(a.createEditor());auto* native=dynamic_cast<RumbleEditor*>(editor.get());auto* surface=editor->getChildComponent(0);
 int rotary=0,linear=0;bool integerFields=true;
 for(auto* child:surface->getChildren())if(auto* s=dynamic_cast<juce::Slider*>(child)){
  (s->getSliderStyle()==juce::Slider::LinearHorizontal?linear:rotary)++;
  if(s->getComponentID()!="decay")integerFields=integerFields&&!s->getTextFromValue(s->getValue()).contains(".");
  auto* q=a.state.getParameter(s->getComponentID());check(q!=nullptr,"every control maps to a stable parameter ID");
  auto wanted=q->convertFrom0to1(.37f);s->setValue(wanted,juce::sendNotificationSync);if(std::abs(raw(a,s->getComponentID().toRawUTF8())-wanted)>.01f*std::max(1.f,std::abs(wanted)))check(false,"GUI control changes intended parameter");
  q->setValueNotifyingHost(.63f);if(std::abs(s->getValue()-q->convertFrom0to1(.63f))>.01f*std::max(1.0,std::abs(s->getValue())))check(false,"host automation updates control");
  if(!(s->isTextBoxEditable()&&!s->getTooltip().isEmpty()))check(false,"numeric entry and tooltip");}
 check(rotary==8&&linear==4&&integerFields,"8 knobs + 4 horizontal filter sliders; integer readouts except Decay");
 bool recoveryHidden=true;for(auto* child:surface->getChildren())if(auto* s=dynamic_cast<juce::Slider*>(child))recoveryHidden=recoveryHidden&&s->getComponentID()!="recovery"&&s->getComponentID()!="duckFreq";
 check(recoveryHidden,"Recovery and Duck Below controls removed from the GUI");
 for(auto* child:surface->getChildren())if(auto* t=dynamic_cast<juce::ToggleButton*>(child))if(t->getButtonText()=="FULL MONO"||t->getButtonText()=="BYPASS"){
  auto id=t->getButtonText()=="FULL MONO"?"fullMono":"bypass";t->setToggleState(true,juce::sendNotificationSync);check(raw(a,id)==1,"toggle controls intended parameter");a.state.getParameter(id)->setValueNotifyingHost(0);check(!t->getToggleState(),"host automation updates toggle");}
 juce::TextButton *audioButton=nullptr,*hostButton=nullptr;for(auto* child:surface->getChildren())if(auto* t=dynamic_cast<juce::TextButton*>(child)){if(t->getButtonText()=="AUDIO TRIGGER")audioButton=t;if(t->getButtonText()=="HOST SYNC")hostButton=t;}
 check(audioButton&&hostButton,"trigger mode buttons present");
 hostButton->onClick();check(raw(a,"shaperMode")==1,"HOST SYNC button sets parameter");
 setParam(a,"shaperMode",0);native->refreshDisplay();check(audioButton->getToggleState()&&!native->waveform().isActive(),"Audio Trigger: waveform inspection disabled");
 setParam(a,"shaperMode",1);native->refreshDisplay();check(hostButton->getToggleState()&&native->waveform().isActive(),"Host Sync: waveform inspection active");
 {juce::ComboBox* spanBox=nullptr;for(auto* child:surface->getChildren())if(auto* c=dynamic_cast<juce::ComboBox*>(child))if(c->getItemText(0)=="1 BEAT")spanBox=c;
  check(spanBox&&spanBox->getNumItems()==6&&spanBox->getItemText(5)=="8 BARS","inspection windows 1 beat .. 8 bars");}
 // Curve editor edits persist through the processor.
 a.setShaperCurve(rumble::curveTemplate(5));native->refreshDisplay();check(native->shaperCurve().curve==rumble::curveTemplate(5),"curve editor follows processor/state changes");
 // Restored state updates existing controls.
 {juce::MemoryBlock memory;a.setCurrentProgram(4);a.getStateInformation(memory);a.setCurrentProgram(0);a.setStateInformation(memory.getData(),int(memory.getSize()));native->refreshDisplay();
  bool ok=true;for(auto* child:surface->getChildren())if(auto* s=dynamic_cast<juce::Slider*>(child))ok=ok&&std::abs(s->getValue()-raw(a,s->getComponentID().toRawUTF8()))<.01f*std::max(1.f,std::abs(raw(a,s->getComponentID().toRawUTF8())));
  check(ok,"restored state updates existing GUI controls");}
 // Feed real production DSP with host transport and drain as the editor does.
 TestTransport clock;a.setPlayHead(&clock);setParam(a,"shaperMode",1);setParam(a,"rumbleGain",0);a.setShaperCurve(rumble::curveTemplate(0));a.prepareToPlay(48000,512);
 for(int block=0;block<400;++block){clock.ppq=block*512/24000.0;clock.barStart=std::floor(clock.ppq/4)*4;for(int j=0;j<512;++j){float x=kickAt(block*512+j);buf.setSample(0,j,x);buf.setSample(1,j,x);}a.processBlock(buf,midi);native->refreshDisplay();}
 check(native->waveform().data().size()>48000&&native->waveform().data().hostWindow(4).valid,"runtime host-synced waveform history receives real DSP frames");
 auto beforeFreeze=native->waveform().data().last().sample;native->waveform().setFrozen(true);a.processBlock(buf,midi);native->refreshDisplay();
 check(native->waveform().data().last().sample==beforeFreeze,"Freeze holds display while processing continues");native->waveform().setFrozen(false);
 for(auto dimensions:{juce::Point<int>(1020,612),juce::Point<int>(1800,1080),juce::Point<int>(1200,720)}){
  editor->setSize(dimensions.x,dimensions.y);bool fits=true;for(auto* child:surface->getChildren())fits=fits&&surface->getLocalBounds().contains(child->getBounds());check(fits,"controls fit scalable surface bounds");}
 for(int block=400;block<520;++block){clock.ppq=block*512/24000.0;clock.barStart=std::floor(clock.ppq/4)*4;for(int j=0;j<512;++j){float x=kickAt(block*512+j);buf.setSample(0,j,x);buf.setSample(1,j,x);}a.processBlock(buf,midi);native->refreshDisplay();}
 auto img=editor->createComponentSnapshot(editor->getLocalBounds(),true,1.5f);
 juce::File path(argc>1?argv[1]:"/tmp/RUMBLE-preview.png");juce::FileOutputStream stream(path);stream.setPosition(0);stream.truncate();juce::PNGImageFormat png;check(stream.openedOk()&&png.writeImageToStream(img,stream),"native editor PNG rendered");
 a.setPlayHead(nullptr);
 std::cout<<"ALL HOST TESTS PASSED\n";
}
