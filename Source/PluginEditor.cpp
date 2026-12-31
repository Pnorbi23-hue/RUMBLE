#include "PluginEditor.h"
#include "BuildVersion.h"
#include "BinaryData.h"
using namespace juce;
namespace {
const std::array<const char*,RumbleEditor::numKnobs> knobIDs{"size","decay","body","drive","tone","amount","dryGain","rumbleGain"};
const std::array<const char*,RumbleEditor::numKnobs> knobNames{"SIZE","DECAY","BODY","DRIVE","TONE","AMOUNT","DRY GAIN","RUMBLE GAIN"};
const std::array<bool,RumbleEditor::numKnobs> knobSmall{false,false,false,false,true,false,true,true};
const std::array<const char*,RumbleEditor::numKnobs> knobHelp{
    "Reverb space size. Changes crossfade stationary delay taps.",
    "Reverb tail duration in seconds.",
    "Low-end weight: asymmetric bass saturation, rounded above 300 Hz. Thick and dense at high settings.",
    "Distortion intensity, from grit to extreme industrial/schranz. Level rises with Drive by design; bass is kept by a parallel low path.",
    "Dark weight (left) versus bright, abrasive texture (right). Also tilts the distortion input while Drive is engaged.",
    "Shaper depth. 100% = the curve directly sets the gain (zero sections fully mute the shaped wet branch). 0% = unity.",
    "Original kick contribution only. MUTE keeps rumble generation and triggering active.",
    "Fully processed rumble level. MUTE silences the rumble contribution."};
const std::array<const char*,RumbleEditor::numSliders> sliderIDs{"reverbHighCut","characterHighCut","mono","shaperLowCut"};
const std::array<const char*,RumbleEditor::numSliders> sliderNames{"HIGH CUT","HIGH CUT","MONO BELOW","LOW CUT"};
const std::array<const char*,RumbleEditor::numSliders> sliderHelp{
    "Reverb high cut: 24 dB/octave low-pass on the reverb output, before Character.",
    "Character high cut: 24 dB/octave low-pass after the distortion, so it also removes generated harmonics.",
    "Side-only 24 dB/octave high-pass on the wet signal: stereo below this frequency is progressively removed. Mid (centred bass) is untouched.",
    "Shaper low cut: 24 dB/octave high-pass on the shaped wet branch (20-1000 Hz). Content below it is removed from the rumble, not passed around the shaper."};
void text(Graphics& g,const String& s,Rectangle<int> r,float size,Colour c=theme::text,Justification j=Justification::centredLeft,bool bold=false){g.setColour(c);g.setFont(FontOptions(size,bold?Font::bold:Font::plain));g.drawText(s,r,j);}
Image recolour(Image src){
    if(!src.isValid())return src;
    Image img=src.convertedToFormat(Image::ARGB);img.duplicateIfShared();
    Image::BitmapData d(img,Image::BitmapData::readWrite);
    for(int y=0;y<d.height;++y)for(int x=0;x<d.width;++x){
        auto c=d.getPixelColour(x,y);if(c.getAlpha()==0)continue;
        float h,s,b;c.getHSB(h,s,b);
        if(s>.1f&&h>.6f&&h<.9f)d.setPixelColour(x,y,Colour::fromHSV(.555f,std::min(1.f,s*1.35f),b,c.getFloatAlpha()));
    }
    return img;
}
Image load(const void* data,int size){return ImageFileFormat::loadFrom(data,size_t(size));}
}
RumbleAssets::RumbleAssets(){
    knobMid=recolour(load(BinaryData::knob_mid_png,BinaryData::knob_mid_pngSize));
    knobSmall=recolour(load(BinaryData::knob_small_png,BinaryData::knob_small_pngSize));
    slider=recolour(load(BinaryData::slider_hor_png,BinaryData::slider_hor_pngSize));
    toggle=recolour(load(BinaryData::switch_button_png,BinaryData::switch_button_pngSize));
    button=recolour(load(BinaryData::button_small_png,BinaryData::button_small_pngSize));
    if(knobMid.isValid())knobMidFrames=knobMid.getHeight()/knobMid.getWidth();
    if(knobSmall.isValid())knobSmallFrames=knobSmall.getHeight()/knobSmall.getWidth();
    if(slider.isValid())sliderFrames=129;
}
RumbleLook::RumbleLook(){
    setColour(Slider::textBoxTextColourId,theme::accent);setColour(Slider::textBoxBackgroundColourId,Colour(0xff15191d));setColour(Slider::textBoxOutlineColourId,Colour(0xff323b44));
    setColour(ComboBox::backgroundColourId,Colour(0xff1f252b));setColour(ComboBox::textColourId,theme::text);setColour(ComboBox::outlineColourId,Colour(0xff3a444e));setColour(ComboBox::arrowColourId,theme::accent);
    setColour(PopupMenu::backgroundColourId,theme::panel);setColour(PopupMenu::textColourId,theme::text);setColour(PopupMenu::highlightedBackgroundColourId,Colour(0xff35607a));
    setColour(TextButton::buttonColourId,Colour(0xff2b333b));setColour(TextButton::buttonOnColourId,Colour(0xff3d6a86));setColour(TextButton::textColourOffId,theme::text);setColour(TextButton::textColourOnId,Colours::white);
    setColour(ToggleButton::textColourId,theme::text);setColour(ToggleButton::tickColourId,theme::accent);
    setColour(TooltipWindow::backgroundColourId,Colour(0xff253541));setColour(TooltipWindow::textColourId,theme::text);
    setColour(Label::textColourId,theme::text);
}
void RumbleLook::drawRotarySlider(Graphics& g,int x,int y,int w,int h,float pos,float,float,Slider& s){
    const bool small=bool(s.getProperties()["small"]);
    const auto& strip=small?assets->knobSmall:assets->knobMid;const int frames=small?assets->knobSmallFrames:assets->knobMidFrames;
    const float size=float(std::min(w,h));const Rectangle<float> dest(float(x)+(float(w)-size)*.5f,float(y)+(float(h)-size)*.5f,size,size);
    if(!strip.isValid()){g.setColour(theme::accent);g.drawEllipse(dest.reduced(4),2);return;}
    const int frame=std::clamp(int(std::lround(pos*float(frames-1))),0,frames-1),fw=strip.getWidth();
    Graphics::ScopedSaveState state(g);if(!s.isEnabled())g.setOpacity(.45f);
    g.drawImage(strip,int(dest.getX()),int(dest.getY()),int(size),int(size),0,frame*fw,fw,fw);
}
void RumbleLook::drawLinearSlider(Graphics& g,int x,int y,int w,int h,float,float,float,Slider::SliderStyle style,Slider& s){
    if(style!=Slider::LinearHorizontal||!assets->slider.isValid()){LookAndFeel_V4::drawLinearSlider(g,x,y,w,h,0,0,0,style,s);return;}
    const auto& strip=assets->slider;const int fw=strip.getWidth(),fh=strip.getHeight()/assets->sliderFrames;
    float dw=float(w),dh=dw*float(fh)/float(fw);if(dh>float(h)){dh=float(h);dw=dh*float(fw)/float(fh);}
    const float prop=float(s.valueToProportionOfLength(s.getValue()));
    const int frame=std::clamp(int(std::lround(prop*float(assets->sliderFrames-1))),0,assets->sliderFrames-1);
    Graphics::ScopedSaveState state(g);if(!s.isEnabled())g.setOpacity(.4f);
    g.drawImage(strip,x+int((float(w)-dw)*.5f),y+int((float(h)-dh)*.5f),int(dw),int(dh),0,frame*fh,fw,fh);
}
void RumbleLook::drawToggleButton(Graphics& g,ToggleButton& b,bool over,bool){
    const auto& strip=assets->toggle;auto r=b.getLocalBounds().toFloat();
    const float sh=std::min(r.getHeight()*.8f,22.f),sw=sh*50.f/26.f;
    Graphics::ScopedSaveState state(g);if(!b.isEnabled())g.setOpacity(.4f);
    if(strip.isValid()){const int fh=strip.getHeight()/6,frame=(b.getToggleState()?1:0)+(over?2:0);
        g.drawImage(strip,int(r.getX()),int(r.getCentreY()-sh*.5f),int(sw),int(sh),0,frame*fh,strip.getWidth(),fh);}
    text(g,b.getButtonText(),b.getLocalBounds().withTrimmedLeft(int(sw)+6),11.5f,b.findColour(ToggleButton::textColourId),Justification::centredLeft,true);
}
void RumbleLook::drawButtonBackground(Graphics& g,Button& b,const Colour&,bool over,bool down){
    const auto& strip=assets->button;
    if(!strip.isValid()){g.setColour(b.getToggleState()||down?theme::accent.withAlpha(.5f):Colour(0xff2b333b));g.fillRoundedRectangle(b.getLocalBounds().toFloat(),4);return;}
    const int fh=strip.getHeight()/6,frame=(b.getToggleState()||down?1:0)+(over?2:0);
    g.drawImage(strip,0,0,b.getWidth(),b.getHeight(),0,frame*fh,strip.getWidth(),fh);
}

// ------------------------------------------------------------------ scope
double RumbleScope::spanBeats() const {
    const double bar=history.empty()?4.0:double(history.last().barBeats);
    switch(span){case 0:return 1;case 1:return 2;case 2:return bar;case 3:return 2*bar;case 4:return 4*bar;default:return 8*bar;}
}
void RumbleScope::update(){
    rumble::ScopeFrame frame;bool fresh=false;
    // Always drain the transport so audio never depends on GUI state.
    for(uint32_t n=0;n<rumble::ScopeQueue::capacity&&processor.scope.pop(frame);++n){
        fresh=true;
        stopped=(frame.flags&rumble::synced)&&!(frame.flags&rumble::playing);
        if(!frozen&&(!stopped||history.empty()))history.append(frame);
    }
    idleTicks=fresh?0:std::min(1000,idleTicks+1);
    const bool wasActive=active;active=processor.state.getRawParameterValue("shaperMode")->load()>.5f;
    // Repaint only when the picture can change; idleTicks<=11 lets the
    // "no audio callbacks" status appear once.
    if(active!=wasActive||(active&&!frozen&&(fresh||idleTicks<=11)))repaint();
}
void RumbleScope::paint(Graphics& g){
    g.fillAll(theme::plot);
    auto plot=getLocalBounds().reduced(38,0).withTrimmedTop(26).withTrimmedBottom(22);
    for(int i=0;i<=4;++i){g.setColour(i==2?theme::grid.brighter(.3f):theme::grid);g.drawHorizontalLine(plot.getY()+i*plot.getHeight()/4,float(plot.getX()),float(plot.getRight()));}
    if(!active){
        text(g,"WAVEFORM INSPECTION  |  HOST SYNC ONLY",plot.withTrimmedBottom(plot.getHeight()/2).withTrimmedTop(plot.getHeight()/4),15,theme::muted,Justification::centred,true);
        text(g,"Set the shaper trigger to HOST SYNC to inspect kick / rumble timing. The shaper editor keeps working.",plot.withTrimmedTop(plot.getHeight()/2),11.5f,theme::muted,Justification::centredTop);
        return;
    }
    auto win=history.hostWindow(spanBeats());
    const auto& last=history.last();
    String status=frozen?"FROZEN":(!win.valid?"WAITING FOR HOST TRANSPORT (TEMPO + POSITION)":(stopped||!(last.flags&rumble::playing)?"TRANSPORT STOPPED  |  DISPLAY HELD":(idleTicks>10?"NO AUDIO CALLBACKS":"HOST SYNC")));
    if(win.valid)status<<"  |  "<<spanName(span)<<"  |  "<<String(int(std::lround(last.bpm)))<<" BPM  |  "<<String(last.barBeats,0)<<" BEATS/BAR";
    if(win.limited)status<<"  |  HISTORY LIMIT";
    text(g,status,{8,4,getWidth()-16,18},11,theme::accent);
    text(g,"Shared time / amplitude scale. Timing aid only, not proof of phase alignment.",{getWidth()/2,4,getWidth()/2-8,18},9.5f,theme::muted,Justification::centredRight);
    text(g,"+1",{4,plot.getY()-7,30,14},10,theme::muted);text(g,"0",{4,plot.getCentreY()-7,30,14},10,theme::muted);text(g,"-1",{4,plot.getBottom()-7,30,14},10,theme::muted);
    text(g,"1",{plot.getRight()+6,plot.getY()-7,24,14},10,theme::curve.withAlpha(.7f));text(g,"0",{plot.getRight()+6,plot.getBottom()-7,24,14},10,theme::curve.withAlpha(.7f));
    if(!win.valid)return;
    // Beat / bar grid from the host's tempo and time signature.
    const double beats=spanBeats(),bar=double(last.barBeats);const bool barGrid=beats>16;
    for(double b=0;b<=beats+1e-6;b+=barGrid?bar:1){
        const int x=plot.getX()+int(std::lround(b/beats*plot.getWidth()));const bool isBar=std::fmod(b+1e-6,bar)<1e-3;
        g.setColour(isBar?theme::grid.brighter(.35f):theme::grid);g.drawVerticalLine(x,float(plot.getY()),float(plot.getBottom()));
        if(b<beats-1e-6&&(isBar||beats<=8))text(g,isBar?String(int(b/bar)+1):String(int(std::fmod(b,bar))+1),{x+3,plot.getBottom()+3,40,14},10,isBar?theme::text:theme::muted);
    }
    const int W=plot.getWidth();const float H=float(plot.getHeight());
    auto audioY=[&](float v){return float(plot.getCentreY())-std::clamp(v,-1.f,1.f)*H*.5f;};
    auto column=[&](int x){double t0=win.start+win.length*x/W,t1=win.start+win.length*(x+1)/W;
        // Overwrite-style sweep: right of "now" shows the previous cycle.
        if(t0>win.now){t0-=win.length;t1-=win.length;}return history.range(t0,t1);};
    std::vector<rumble::ScopeRange> cols(static_cast<size_t>(W));for(int x=0;x<W;++x)cols[size_t(x)]=column(x);
    auto band=[&](int laneA,int laneB,Colour c){
        g.setColour(c.withAlpha(theme::traceAlpha));
        for(int x=0;x<W;++x){const auto& r=cols[size_t(x)];if(!r.valid)continue;
            float top=audioY(std::max(r.hi[size_t(laneA)],r.hi[size_t(laneB)])),bottom=audioY(std::min(r.lo[size_t(laneA)],r.lo[size_t(laneB)]));
            if(bottom-top<theme::traceMinThickness){const float m=(top+bottom)*.5f;top=m-theme::traceMinThickness*.5f;bottom=m+theme::traceMinThickness*.5f;}
            g.fillRect(float(plot.getX()+x),top,1.f,bottom-top);}
    };
    {Graphics::ScopedSaveState s(g);g.reduceClipRegion(plot);
        if(showWet)band(rumble::wetL,rumble::wetR,theme::rumble);
        if(showKick)band(rumble::kickL,rumble::kickR,theme::kick);
        if(showCurve){Path p;bool first=true;
            for(int x=0;x<W;++x){const auto& r=cols[size_t(x)];if(!r.valid){first=true;continue;}const float y=float(plot.getBottom())-std::clamp(r.lo[rumble::duckLane],0.f,1.f)*H;
                if(first){p.startNewSubPath(float(plot.getX()+x),y);first=false;}else p.lineTo(float(plot.getX()+x),y);}
            Path dashed;const float dash[]{5,3};PathStrokeType(1.6f).createDashedStroke(dashed,p,dash,2);g.setColour(theme::curve.withAlpha(.85f));g.fillPath(dashed);}
        const float nowX=float(plot.getX())+float((win.now-win.start)/win.length)*float(W);
        g.setColour(theme::text.withAlpha(.35f));g.drawVerticalLine(int(nowX),float(plot.getY()),float(plot.getBottom()));
    }
}

// ------------------------------------------------------------------ curve editor
Rectangle<float> CurveEditor::plot() const {return getLocalBounds().toFloat().reduced(10,0).withTrimmedTop(22).withTrimmedBottom(18);}
Point<float> CurveEditor::toScreen(float x,float y) const {auto r=plot();return {r.getX()+x*r.getWidth(),r.getBottom()-y*r.getHeight()};}
int CurveEditor::hitPoint(Point<float> m) const {for(int i=0;i<curve.count;++i)if(toScreen(curve.p[size_t(i)].x,curve.p[size_t(i)].y).getDistanceFrom(m)<9)return i;return -1;}
void CurveEditor::refresh(){
    const auto rev=processor.curveRevision.load();
    if(rev!=seenRevision&&dragPoint<0&&dragSegment<0){curve=processor.getShaperCurve();seenRevision=rev;}
    phase=processor.shaperPhase.load();
    const std::array<float,5> now{phase,float(processor.shaperHostActive.load()),processor.hostBpm.load(),processor.state.getRawParameterValue("shaperRate")->load(),processor.state.getRawParameterValue("amount")->load()};
    if(now!=shown||paintedRevision!=seenRevision){shown=now;paintedRevision=seenRevision;repaint();}
}
// The curve is not a parameter, so the host must be told the session changed.
void CurveEditor::notifyHost(){processor.updateHostDisplay(AudioProcessorListener::ChangeDetails{}.withNonParameterStateChanged(true));}
void CurveEditor::commit(){curve.sanitize();processor.setShaperCurve(curve);seenRevision=processor.curveRevision.load();repaint();}
void CurveEditor::paint(Graphics& g){
    g.setColour(theme::plot);g.fillRoundedRectangle(getLocalBounds().toFloat(),4);
    const auto r=plot();
    const int rate=std::clamp(int(processor.state.getRawParameterValue("shaperRate")->load()),0,rumble::numShaperRates-1);
    const double ms=rumble::shaperRateBeats(rate)*60.0/double(processor.hostBpm.load())*1000;
    const float amount=processor.state.getRawParameterValue("amount")->load();
    for(int i=0;i<=4;++i){const float x=r.getX()+r.getWidth()*float(i)/4;g.setColour(theme::grid);g.drawVerticalLine(int(x),r.getY(),r.getBottom());
        text(g,String(int(std::lround(ms*i/4)))+" ms",{std::clamp(int(x)-24,2,getWidth()-50),int(r.getBottom())+2,48,14},9.5f,theme::muted,i==0?Justification::centredLeft:(i==4?Justification::centredRight:Justification::centred));}
    for(float y:{0.f,.5f,1.f}){g.setColour(theme::grid);g.drawHorizontalLine(int(toScreen(0,y).y),r.getX(),r.getRight());}
    text(g,String("ONE CYCLE = ")+rumble::shaperRateName(rate)+"  |  "+String(int(std::lround(ms)))+" ms",{8,3,getWidth()-16,16},10.5f,theme::accent);
    Path line,fill,effective;const int steps=int(r.getWidth());
    for(int i=0;i<=steps;++i){const float x=float(i)/float(steps),y=curve.eval(x);auto p=toScreen(x,y);auto e=toScreen(x,(1-amount)+amount*y);
        if(i==0){line.startNewSubPath(p);fill.startNewSubPath(r.getX(),r.getBottom());effective.startNewSubPath(e);}line.lineTo(p);fill.lineTo(p);if(i)effective.lineTo(e);}
    fill.lineTo(r.getRight(),r.getBottom());fill.closeSubPath();
    g.setColour(theme::accent.withAlpha(.13f));g.fillPath(fill);
    if(amount<.999f){g.setColour(theme::curve.withAlpha(.45f));g.strokePath(effective,PathStrokeType(1.2f));}
    g.setColour(theme::accent);g.strokePath(line,PathStrokeType(2.2f));
    for(int i=0;i<curve.count;++i){auto p=toScreen(curve.p[size_t(i)].x,curve.p[size_t(i)].y);g.setColour(i==dragPoint?Colours::white:theme::accent);
        if(i==0||i==curve.count-1)g.fillRect(Rectangle<float>(8,8).withCentre(p));else g.fillEllipse(Rectangle<float>(9,9).withCentre(p));}
    if(phase<1||processor.shaperHostActive.load()){const float x=r.getX()+phase*r.getWidth();g.setColour(theme::text.withAlpha(.5f));g.drawVerticalLine(int(x),r.getY(),r.getBottom());}
}
void CurveEditor::mouseDown(const MouseEvent& e){
    dragPoint=hitPoint(e.position);dragSegment=-1;
    if(dragPoint<0){auto r=plot();const float x=std::clamp((e.position.x-r.getX())/r.getWidth(),0.f,1.f);
        for(int i=0;i+1<curve.count;++i)if(x>=curve.p[size_t(i)].x&&x<=curve.p[size_t(i+1)].x&&curve.p[size_t(i+1)].x>curve.p[size_t(i)].x){dragSegment=i;dragStartC=curve.p[size_t(i)].c;dragStartY=e.position.y;break;}}
}
void CurveEditor::mouseDrag(const MouseEvent& e){
    auto r=plot();
    if(dragPoint>=0){
        auto& q=curve.p[size_t(dragPoint)];
        float x=(e.position.x-r.getX())/r.getWidth(),y=(r.getBottom()-e.position.y)/r.getHeight();
        if(dragPoint==0)x=0;else if(dragPoint==curve.count-1)x=1;
        else x=std::clamp(x,curve.p[size_t(dragPoint-1)].x,curve.p[size_t(dragPoint+1)].x);
        q.x=x;q.y=std::clamp(y,0.f,1.f);commit();
    }else if(dragSegment>=0){
        const bool rising=curve.p[size_t(dragSegment+1)].y>=curve.p[size_t(dragSegment)].y;const float delta=(dragStartY-e.position.y)/80.f;
        curve.p[size_t(dragSegment)].c=std::clamp(dragStartC+(rising?-delta:delta),-1.f,1.f);commit();
    }
}
void CurveEditor::mouseUp(const MouseEvent&){if(dragPoint>=0||dragSegment>=0)notifyHost();dragPoint=dragSegment=-1;repaint();}
void CurveEditor::mouseDoubleClick(const MouseEvent& e){
    const int hit=hitPoint(e.position);
    // The second press already started a drag whose index is stale once a point
    // is added or removed; a small movement would then move the wrong point.
    dragPoint=dragSegment=-1;
    if(hit>0&&hit<curve.count-1){for(int i=hit;i+1<curve.count;++i)curve.p[size_t(i)]=curve.p[size_t(i+1)];--curve.count;commit();notifyHost();return;}
    if(hit<0&&curve.count<rumble::ShaperCurve::maxPoints){auto r=plot();
        curve.p[size_t(curve.count++)]={std::clamp((e.position.x-r.getX())/r.getWidth(),.001f,.999f),std::clamp((r.getBottom()-e.position.y)/r.getHeight(),0.f,1.f),0};commit();notifyHost();}
}

// ------------------------------------------------------------------ meters
void RumbleMeters::update(){input=std::max(processor.inMeter.exchange(0),input*.82f);output=std::max(processor.outMeter.exchange(0),output*.82f);inClip=processor.inputClip.load();outClip=processor.outputClip.load();repaint();}
void RumbleMeters::mouseDown(const MouseEvent&){processor.inputClip=false;processor.outputClip=false;update();}
void RumbleMeters::paint(Graphics& g){
    auto meter=[&](int x,const String& name,float value,bool clipped){text(g,name,{x,2,58,20},10,theme::muted,Justification::centredLeft,true);float db=Decibels::gainToDecibels(value,-72.f);Rectangle<float> bar(float(x+62),9,260,6);g.setColour(theme::grid);g.fillRoundedRectangle(bar,3);g.setColour(clipped?theme::clip:theme::accent);g.fillRoundedRectangle(bar.withWidth(260*std::clamp((db+60)/60,0.f,1.f)),3);text(g,db<=-72?"-inf dBFS":String(int(std::lround(db)))+" dBFS",{x+328,1,72,22},11,theme::text);text(g,clipped?"CLIP":"",{x+398,1,40,22},10,theme::clip,Justification::centredLeft,true);};
    meter(0,"INPUT",input,inClip);meter(450,"OUTPUT",output,outClip);
    text(g,"Peak hold | click meters to clear clips",{0,24,400,16},9.5f,theme::muted);
    text(g,"UI elements: Neptune Kit by Nataliia Hera (UI Mother), recoloured. See CREDITS.",{450,24,getWidth()-450,16},9.5f,theme::muted,Justification::centredRight);
}

// ------------------------------------------------------------------ editor
RumbleEditor::RumbleEditor(RumbleProcessor& p):AudioProcessorEditor(p),processor(p),scope(p),curveEditor(p),meters(p){
    rumble::ScopeFrame stale;for(uint32_t i=0;i<rumble::ScopeQueue::capacity&&processor.scope.pop(stale);++i){}
    processor.inMeter.store(0);processor.outMeter.store(0);
    setLookAndFeel(&look);addAndMakeVisible(surface);
    for(auto* c:std::initializer_list<Component*>{&scope,&curveEditor,&meters})surface.addAndMakeVisible(c);
    setResizable(true,true);setResizeLimits(1020,612,1800,1080);getConstrainer()->setFixedAspectRatio(1200.0/720);
    setSize(1200,720);
    for(size_t i=0;i<knobs.size();++i){auto& s=knobs[i];surface.addAndMakeVisible(s);s.setSliderStyle(Slider::RotaryHorizontalVerticalDrag);s.setTextBoxStyle(Slider::TextBoxBelow,false,72,18);
        s.setName(knobNames[i]);s.setTitle(knobNames[i]);s.setComponentID(knobIDs[i]);s.getProperties().set("small",knobSmall[i]);
        auto* param=processor.state.getParameter(knobIDs[i]);s.setDoubleClickReturnValue(true,param->convertFrom0to1(param->getDefaultValue()));
        s.setTooltip(String(knobHelp[i])+" Drag to adjust; double-click to reset; click the value to type.");
        auto& l=knobLabels[i];l.setText(knobNames[i],dontSendNotification);l.setJustificationType(Justification::centred);l.setFont(FontOptions(11,Font::bold));l.setColour(Label::textColourId,theme::text);surface.addAndMakeVisible(l);
        sliderAttachments.push_back(std::make_unique<AudioProcessorValueTreeState::SliderAttachment>(p.state,knobIDs[i],s));
    }
    for(size_t i=0;i<sliders.size();++i){auto& s=sliders[i];surface.addAndMakeVisible(s);s.setSliderStyle(Slider::LinearHorizontal);s.setTextBoxStyle(i==2?Slider::TextBoxBelow:Slider::TextBoxRight,false,i==2?72:62,18);
        s.setName(sliderNames[i]);s.setTitle(sliderNames[i]);s.setComponentID(sliderIDs[i]);
        auto* param=processor.state.getParameter(sliderIDs[i]);s.setDoubleClickReturnValue(true,param->convertFrom0to1(param->getDefaultValue()));
        s.setTooltip(String(sliderHelp[i])+" Double-click to reset; click the value to type.");
        auto& l=sliderLabels[i];l.setText(sliderNames[i],dontSendNotification);l.setFont(FontOptions(10.5f,Font::bold));l.setColour(Label::textColourId,theme::muted);surface.addAndMakeVisible(l);
        sliderAttachments.push_back(std::make_unique<AudioProcessorValueTreeState::SliderAttachment>(p.state,sliderIDs[i],s));
    }
    for(int i=0;i<p.getNumPrograms();++i)presets.addItem(p.getProgramName(i),i+1);
    presets.onChange=[this]{if(presets.getSelectedId()>0){processor.setCurrentProgram(presets.getSelectedId()-1);presetName=processor.getProgramName(processor.getCurrentProgram());rememberPreset();}};
    for(int i=0;i<6;++i)span.addItem(RumbleScope::spanName(i),i+1);span.setSelectedId(3,dontSendNotification);span.onChange=[this]{scope.setSpan(span.getSelectedId()-1);};
    for(int i=0;i<rumble::numShaperRates;++i)rate.addItem(rumble::shaperRateName(i),i+1);
    rateAttachment=std::make_unique<AudioProcessorValueTreeState::ComboBoxAttachment>(p.state,"shaperRate",rate);
    templates.setTextWhenNothingSelected("LOAD SHAPE");for(int i=0;i<rumble::numCurveTemplates;++i)templates.addItem(rumble::curveTemplateName(i),i+1);
    templates.onChange=[this]{if(int id=templates.getSelectedId();id>0){processor.setShaperCurve(rumble::curveTemplate(id-1));processor.updateHostDisplay(AudioProcessorListener::ChangeDetails{}.withNonParameterStateChanged(true));templates.setSelectedId(0,dontSendNotification);}};
    for(auto* c:std::initializer_list<Component*>{&presets,&save,&load,&bypass,&fullMono,&span,&freeze,&kick,&wet,&curveToggle,&rate,&templates,&audioMode,&hostMode})surface.addAndMakeVisible(c);
    bypassAttachment=std::make_unique<AudioProcessorValueTreeState::ButtonAttachment>(p.state,"bypass",bypass);
    monoAttachment=std::make_unique<AudioProcessorValueTreeState::ButtonAttachment>(p.state,"fullMono",fullMono);
    modeAttachment=std::make_unique<ParameterAttachment>(*p.state.getParameter("shaperMode"),[this](float v){hostMode.setToggleState(v>.5f,dontSendNotification);audioMode.setToggleState(v<=.5f,dontSendNotification);updateView();});
    modeAttachment->sendInitialUpdate();
    audioMode.onClick=[this]{modeAttachment->setValueAsCompleteGesture(0);};hostMode.onClick=[this]{modeAttachment->setValueAsCompleteGesture(1);};
    kick.setColour(ToggleButton::textColourId,theme::kick);wet.setColour(ToggleButton::textColourId,theme::rumble);curveToggle.setColour(ToggleButton::textColourId,theme::curve);
    for(auto* t:{&kick,&wet,&curveToggle}){t->setToggleState(true,dontSendNotification);t->onClick=[this]{scope.setVisibility(kick.getToggleState(),wet.getToggleState(),curveToggle.getToggleState());};}
    freeze.setClickingTogglesState(true);freeze.onClick=[this]{scope.setFrozen(freeze.getToggleState());};
    span.setTooltip("Inspection window in host musical time (tempo and time signature from the DAW).");
    freeze.setTooltip("Freeze the display only. Audio and automation keep running.");
    kick.setTooltip("Original input before Dry Gain (latency-aligned like the dry path).");
    wet.setTooltip("Final rumble after all wet processing and Rumble Gain, before summing with the dry kick.");
    curveToggle.setTooltip("Dashed line: actual applied shaper gain, on its own 0-1 scale (right axis).");
    audioMode.setTooltip("Each detected kick onset restarts the curve (timing only; kick level never sets depth).");
    hostMode.setTooltip("Curve follows host tempo and musical position. Falls back to audio triggering while the transport is stopped.");
    rate.setTooltip("Shaper cycle length (musical).");templates.setTooltip("Load a starting shape, then edit it. Custom curves are saved with the session and presets.");
    curveEditor.setTooltip("Drag points to move them. Drag a line to bend it. Double-click to add or remove a point.");
    fullMono.setTooltip("Removes the entire wet Side signal: identical wet left/right.");
    save.onClick=[this]{savePreset();};load.onClick=[this]{loadPreset();};
    presetName=p.getProgramName(p.getCurrentProgram());rememberPreset();updateView();resized();refreshDisplay();startTimerHz(30);
}
RumbleEditor::~RumbleEditor(){stopTimer();setLookAndFeel(nullptr);}
void RumbleEditor::rememberPreset(){for(size_t i=0;i<baseline.size();++i)baseline[i]=processor.presetReference[i].load();revision=processor.presetRevision.load();modified=false;presets.setText(presetName,dontSendNotification);}
void RumbleEditor::updateView(){
    const bool host=processor.state.getRawParameterValue("shaperMode")->load()>.5f;
    for(auto* c:std::initializer_list<Component*>{&span,&freeze,&kick,&wet,&curveToggle})c->setEnabled(host);
}
void RumbleEditor::resized(){
    surface.setBounds(0,0,1200,720);surface.setTransform(AffineTransform::scale(float(getWidth())/1200.f));
    presets.setBounds(430,15,300,28);save.setBounds(742,15,62,28);load.setBounds(810,15,62,28);bypass.setBounds(1080,16,100,26);
    // Scope (left).
    scope.setBounds(20,98,780,302);
    span.setBounds(28,68,110,24);kick.setBounds(150,68,80,24);wet.setBounds(234,68,96,24);curveToggle.setBounds(334,68,90,24);freeze.setBounds(712,68,80,24);
    // Bottom panels (left).
    auto knob=[&](int i,int cx,int y,int size){knobLabels[size_t(i)].setBounds(cx-50,y,100,16);knobs[size_t(i)].setBounds(cx-size/2,y+16,size,size+20);};
    auto slider=[&](int i,int x,int y,int w){sliderLabels[size_t(i)].setBounds(x,y,w,14);sliders[size_t(i)].setBounds(x,y+14,w,30);};
    knob(0,70,444,74);knob(1,160,444,74);slider(0,30,566,170);
    knob(2,270,444,74);knob(3,360,444,74);knob(4,450,452,60);slider(1,230,566,270);
    sliderLabels[2].setBounds(532,444,130,14);sliders[2].setBounds(526,460,138,52);fullMono.setBounds(538,530,128,26);
    knob(6,722,444,56);knob(7,722,544,56);
    // Shaper (right).
    audioMode.setBounds(828,96,168,28);hostMode.setBounds(1000,96,168,28);
    rate.setBounds(828,130,110,26);templates.setBounds(944,130,224,26);
    curveEditor.setBounds(828,162,340,262);
    knob(5,880,444,80);slider(3,948,470,220);
    meters.setBounds(20,668,1160,44);
}
void RumbleEditor::paint(Graphics& g){
    g.fillAll(theme::background);g.addTransform(AffineTransform::scale(float(getWidth())/1200.f));
    text(g,"RUMBLE",{20,10,140,34},28,theme::text,Justification::centredLeft,true);
    text(g,String("v")+RUMBLE_VERSION,{150,22,80,16},13,theme::accent,Justification::centredLeft,true);
    text(g,"NO LIMIT PLUGINS  |  TECHNO RUMBLE GENERATOR",{22,42,380,12},9,theme::muted);
    g.setColour(theme::grid);g.drawHorizontalLine(58,20,1180);
    auto panel=[&](Rectangle<int> r,const char* title,const char* hint){g.setColour(theme::panel);g.fillRoundedRectangle(r.toFloat(),6);g.setColour(theme::panelEdge);g.drawRoundedRectangle(r.toFloat(),6,.8f);
        text(g,title,{r.getX()+10,r.getY()+6,r.getWidth()-20,16},12,theme::accent,Justification::centredLeft,true);if(*hint)text(g,hint,{r.getX()+10,r.getBottom()-18,r.getWidth()-20,14},9,theme::muted);};
    panel({20,64,780,340},"","");
    text(g,"KICK / RUMBLE TIMING",{440,70,260,20},11,theme::muted,Justification::centredRight,true);
    panel({20,414,190,242},"SPACE","REVERB HIGH CUT 24 dB/OCT");
    panel({220,414,290,242},"CHARACTER","HIGH CUT AFTER DISTORTION 24 dB/OCT");
    panel({520,414,150,242},"LOW END","SIDE-ONLY HP 24 dB/OCT");
    panel({680,414,120,242},"LEVELS","");
    panel({816,64,364,592},"SHAPER","");
    text(g,"DIRECT GAIN CURVE  |  NO THRESHOLD / RATIO",{900,70,268,16},9,theme::muted,Justification::centredRight);
    g.setColour(theme::muted);g.setFont(FontOptions(9));g.drawMultiLineText("LOW CUT 24 dB/OCT on the shaped wet branch.\nRemoved lows are not passed around the shaper.",948,535,224);
    text(g,"At 100% AMOUNT, zero sections of the curve fully mute the rumble.",{828,620,340,16},9.5f,theme::muted);
}
void RumbleEditor::refreshDisplay(){
    scope.update();curveEditor.refresh();meters.update();
    sliders[2].setEnabled(!fullMono.getToggleState());updateView();
    if(processor.presetRevision.load()!=revision){presetName=processor.getProgramName(processor.getCurrentProgram());rememberPreset();}
    bool dirty=processor.shaperCurveModified();for(size_t i=0;i<baseline.size();++i)if(String(parameterIDs[i])!="bypass")dirty|=std::abs(baseline[i]-processor.state.getRawParameterValue(parameterIDs[i])->load())>1.e-5f;
    if(dirty!=modified){modified=dirty;presets.setText(presetName+(dirty?"  *":""),dontSendNotification);}
}
void RumbleEditor::timerCallback(){refreshDisplay();}
void RumbleEditor::savePreset(){
    chooser=std::make_unique<FileChooser>("Save RUMBLE preset",File::getSpecialLocation(File::userDocumentsDirectory).getChildFile("My Rumble.rumblepreset"),"*.rumblepreset");
    chooser->launchAsync(FileBrowserComponent::saveMode|FileBrowserComponent::canSelectFiles|FileBrowserComponent::warnAboutOverwriting,[safe=Component::SafePointer<RumbleEditor>(this)](const FileChooser& f){if(!safe)return;auto file=f.getResult();if(file==File{})return;MemoryBlock data;safe->processor.getStateInformation(data);if(!file.withFileExtension("rumblepreset").replaceWithData(data.getData(),data.getSize()))AlertWindow::showMessageBoxAsync(MessageBoxIconType::WarningIcon,"Preset","Could not save this preset.");else {safe->presetName=file.getFileNameWithoutExtension();safe->processor.markPresetClean();safe->rememberPreset();}});
}
void RumbleEditor::loadPreset(){
    chooser=std::make_unique<FileChooser>("Load RUMBLE preset",File::getSpecialLocation(File::userDocumentsDirectory),"*.rumblepreset");
    chooser->launchAsync(FileBrowserComponent::openMode|FileBrowserComponent::canSelectFiles,[safe=Component::SafePointer<RumbleEditor>(this)](const FileChooser& f){if(!safe)return;MemoryBlock data;auto file=f.getResult();if(!file.existsAsFile())return;if(file.getSize()>1024*1024||!file.loadFileAsData(data))return;safe->processor.setStateInformation(data.getData(),int(data.getSize()));safe->presetName=file.getFileNameWithoutExtension();safe->processor.markPresetClean();safe->rememberPreset();});
}
