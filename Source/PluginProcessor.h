#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "Engine/AudioEngine.h"

class ToneDrawProcessor : public juce::AudioProcessor
{
public:
    ToneDrawProcessor();

    void prepareToPlay (double, int) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>& b, juce::MidiBuffer&) override          { run (b, false); }
    void processBlock (juce::AudioBuffer<double>& b, juce::MidiBuffer&) override         { run (b, false); }
    void processBlockBypassed (juce::AudioBuffer<float>& b, juce::MidiBuffer&) override  { run (b, true); }
    void processBlockBypassed (juce::AudioBuffer<double>& b, juce::MidiBuffer&) override { run (b, true); }
    bool supportsDoublePrecisionProcessing() const override { return true; }

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "ToneDraw"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 8.0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    void clearCapture() { const juce::ScopedLock sl (getCallbackLock()); engine.clearCapture(); }

    td::AudioEngine engine;
    juce::AudioProcessorValueTreeState params;
    std::array<std::array<float, td::numParams>, td::numEffects> drafts;   // settings for new regions

private:
    template <typename T> void run (juce::AudioBuffer<T>&, bool bypassed);
    std::array<std::atomic<float>*, td::numEffects> mixP {}, onP {};
    std::atomic<float>* inP = nullptr;
    std::atomic<float>* outP = nullptr;
    juce::SmoothedValue<float> inGain, outGain;
    std::array<juce::SmoothedValue<float>, td::numEffects> mixSmooth;
};
