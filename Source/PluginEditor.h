#pragma once
#include "PluginProcessor.h"

// All display colours live here so the waveform look is easy to restyle.
namespace theme {
inline const juce::Colour background{0xff1a1e23},panel{0xff252a30},panelEdge{0xff363d45},plot{0xff12161a},grid{0xff2c343c},
    accent{0xff8fd3ff},text{0xffe8edf1},muted{0xff8b98a4},
    kick{0xffffa64d},rumble{0xff5cc8ff},curve{0xfff2f2f2},clip{0xffff7a6b};
inline constexpr float traceAlpha=.55f,traceMinThickness=1.8f;
}

// Neptune Kit film strips, recoloured from lavender to the RUMBLE light blue.
struct RumbleAssets {
    RumbleAssets();
    juce::Image knobMid,knobSmall,slider,toggle,button;
    int knobMidFrames=129,knobSmallFrames=129,sliderFrames=129;
};

class RumbleLook final : public juce::LookAndFeel_V4 {
public:
    RumbleLook();
    void drawRotarySlider(juce::Graphics&,int,int,int,int,float,float,float,juce::Slider&) override;
    void drawLinearSlider(juce::Graphics&,int,int,int,int,float,float,float,juce::Slider::SliderStyle,juce::Slider&) override;
    void drawToggleButton(juce::Graphics&,juce::ToggleButton&,bool,bool) override;
    void drawButtonBackground(juce::Graphics&,juce::Button&,const juce::Colour&,bool,bool) override;
    juce::Font getTextButtonFont(juce::TextButton&,int) override {return juce::Font(juce::FontOptions(12.f,juce::Font::bold));}
    juce::SharedResourcePointer<RumbleAssets> assets;
};

// Host-synchronized kick/rumble inspection. Active only in HOST SYNC.
class RumbleScope final : public juce::Component {
public:
    explicit RumbleScope(RumbleProcessor& p):processor(p){}
    void update();
    void paint(juce::Graphics&) override;
    void setFrozen(bool f){frozen=f;repaint();}
    void setSpan(int index){span=std::clamp(index,0,5);repaint();}
    void setVisibility(bool k,bool w,bool c){showKick=k;showWet=w;showCurve=c;repaint();}
    double spanBeats() const;
    bool isActive() const {return active;}
    const rumble::ScopeHistory& data()const{return history;}
    bool isFrozen()const{return frozen;}
    static const char* spanName(int i){static const char* n[]{"1 BEAT","2 BEATS","1 BAR","2 BARS","4 BARS","8 BARS"};return n[std::clamp(i,0,5)];}
private:
    RumbleProcessor& processor;rumble::ScopeHistory history;
    bool frozen=false,stopped=false,showKick=true,showWet=true,showCurve=true,active=false;
    int span=2,idleTicks=0;
};

// Editable shaper curve: one cycle; points, segment curvature, live playhead.
class CurveEditor final : public juce::Component,public juce::SettableTooltipClient {
public:
    explicit CurveEditor(RumbleProcessor& p):processor(p){}
    void paint(juce::Graphics&) override;
    void mouseDown(const juce::MouseEvent&) override;
    void mouseDrag(const juce::MouseEvent&) override;
    void mouseUp(const juce::MouseEvent&) override;
    void mouseDoubleClick(const juce::MouseEvent&) override;
    void refresh();
    rumble::ShaperCurve curve;
private:
    juce::Rectangle<float> plot() const;
    juce::Point<float> toScreen(float x,float y) const;
    int hitPoint(juce::Point<float>) const;
    void commit();void notifyHost();
    RumbleProcessor& processor;
    int dragPoint=-1,dragSegment=-1;float dragStartC=0,dragStartY=0;unsigned seenRevision=~0u,paintedRevision=0;float phase=1;
    std::array<float,5> shown{-1,-1,-1,-1,-1};
};

class RumbleMeters final : public juce::Component {
public:
    explicit RumbleMeters(RumbleProcessor& p):processor(p){}
    void update();void paint(juce::Graphics&) override;
    void mouseDown(const juce::MouseEvent&) override;
private:
    RumbleProcessor& processor;float input=0,output=0;bool inClip=false,outClip=false;
};

class RumbleEditor final : public juce::AudioProcessorEditor,private juce::Timer {
public:
    explicit RumbleEditor(RumbleProcessor&);
    ~RumbleEditor() override;
    void paint(juce::Graphics&) override;void resized() override;
    void refreshDisplay(); // same refresh used by message timer and native runtime tests
    RumbleScope& waveform(){return scope;}
    CurveEditor& shaperCurve(){return curveEditor;}
    static constexpr int numKnobs=8,numSliders=4;
private:
    void timerCallback() override;void savePreset();void loadPreset();void rememberPreset();void updateView();
    RumbleProcessor& processor;RumbleLook look;juce::Component surface;
    RumbleScope scope;CurveEditor curveEditor;RumbleMeters meters;juce::TooltipWindow tips{this,650};
    std::array<juce::Slider,numKnobs> knobs;std::array<juce::Label,numKnobs> knobLabels;
    std::array<juce::Slider,numSliders> sliders;std::array<juce::Label,numSliders> sliderLabels;
    std::vector<std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>> sliderAttachments;
    juce::ComboBox presets,span,rate,templates;
    juce::TextButton save{"SAVE"},load{"LOAD"},freeze{"FREEZE"},audioMode{"AUDIO TRIGGER"},hostMode{"HOST SYNC"};
    juce::ToggleButton bypass{"BYPASS"},fullMono{"FULL MONO"},kick{"KICK"},wet{"RUMBLE"},curveToggle{"CURVE"};
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> bypassAttachment,monoAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> rateAttachment;
    std::unique_ptr<juce::ParameterAttachment> modeAttachment;
    std::unique_ptr<juce::FileChooser> chooser;
    std::array<float,parameterIDs.size()> baseline{};unsigned revision=0;juce::String presetName;bool modified=false;
};
