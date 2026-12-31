#pragma once
#include <JuceHeader.h>
#include "RumbleDSP.h"
#include "ScopeData.h"

// Active parameters (preset reference / modified tracking). IDs are stable.
inline const std::array<const char*,16> parameterIDs{"size","decay","reverbHighCut","body","drive","tone","characterHighCut","mono","fullMono",
    "shaperMode","shaperRate","amount","shaperLowCut","dryGain","rumbleGain","bypass"};
// Deprecated IDs kept registered (inactive) so existing host sessions and
// automation lanes keep their parameter identity: mix (1.2), duckFreq,
// recovery and filter (1.5). They never reach the DSP.
inline const std::array<const char*,4> legacyParameterIDs{"mix","duckFreq","recovery","filter"};

// Single-writer / single-reader wait-free triple buffer for the shaper curve.
class CurveExchange {
public:
    void write(const rumble::ShaperCurve& c){slots[size_t(back)]=c;back=middle.exchange(back|dirty)&3;}
    bool read(rumble::ShaperCurve& out){
        if(!(middle.load(std::memory_order_acquire)&dirty))return false;
        front=middle.exchange(front)&3;out=slots[size_t(front)];return true;
    }
private:
    static constexpr int dirty=4;
    std::array<rumble::ShaperCurve,3> slots{};
    int back=0,front=1;std::atomic<int> middle{2};
};

class RumbleProcessor final : public juce::AudioProcessor {
public:
    RumbleProcessor();
    void prepareToPlay(double,int) override;
    void releaseResources() override {}
    // Host reset: clear reverb tail and filter memory on the next audio block.
    void reset() override {resetPending.store(true);}
    void processBlock(juce::AudioBuffer<float>&,juce::MidiBuffer&) override;
    void processBlockBypassed(juce::AudioBuffer<float>&,juce::MidiBuffer&) override;
    bool isBusesLayoutSupported(const BusesLayout&) const override;
    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override {return true;}
    const juce::String getName() const override {return JucePlugin_Name;}
    bool acceptsMidi() const override {return false;}
    bool producesMidi() const override {return false;}
    double getTailLengthSeconds() const override {return 60;}
    int getNumPrograms() override;
    int getCurrentProgram() override {return currentProgram.load();}
    void setCurrentProgram(int) override;
    const juce::String getProgramName(int) override;
    void changeProgramName(int,const juce::String&) override {}
    void getStateInformation(juce::MemoryBlock&) override;
    void setStateInformation(const void*,int) override;
    juce::AudioProcessorParameter* getBypassParameter() const override {return state.getParameter("bypass");}
    rumble::Settings settings() const;
    // Shaper curve: message/non-audio threads only.
    void setShaperCurve(const rumble::ShaperCurve&);
    rumble::ShaperCurve getShaperCurve() const;
    std::atomic<unsigned> curveRevision{0};
    bool shaperCurveModified() const {const juce::ScopedLock lock(curveLock);return editCurve!=presetCurve;}

    juce::AudioProcessorValueTreeState state;
    std::atomic<float> inMeter{0},outMeter{0},reduction{1},wetMeter{0},actualMonoHz{130},shaperPhase{1},hostBpm{120};
    std::atomic<bool> shaperHostActive{false},hostPlaying{false},hostSynced{false};
    static juce::AudioProcessorValueTreeState::ParameterLayout layout();
    rumble::ScopeQueue scope;
    std::atomic<bool> inputClip{false},outputClip{false};
    std::atomic<unsigned> presetRevision{0};
    std::array<std::atomic<float>,parameterIDs.size()> presetReference{};
    void markPresetClean(){for(size_t i=0;i<parameterIDs.size();++i)presetReference[i].store(parameterValues[i]->load());const juce::ScopedLock lock(curveLock);presetCurve=editCurve;}
    static constexpr int stateVersion=3;
private:
    void process(juce::AudioBuffer<float>&,bool);
    rumble::Engine engine;
    mutable juce::CriticalSection curveLock;rumble::ShaperCurve editCurve=rumble::curveTemplate(0),presetCurve=editCurve;
    CurveExchange curveExchange;rumble::ShaperCurve audioCurve=rumble::curveTemplate(0);
    std::array<std::atomic<float>*,parameterIDs.size()> parameterValues{}; // same order as parameterIDs
    std::atomic<bool> resetPending{false};
    uint64_t scopeSample=0;uint32_t scopeEpoch=0;
    double scopeRate=48000,lastPPQ=0,lastBpm=0,lastBar=4;
    int lastBlock=0;bool hadSync=false,lastPlaying=false;
    std::atomic<int> currentProgram{0};
};
