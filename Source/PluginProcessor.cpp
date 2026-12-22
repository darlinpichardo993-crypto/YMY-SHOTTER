#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "Engine/StateManager.h"

static juce::AudioProcessorValueTreeState::ParameterLayout makeLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    for (int t = 0; t < td::numEffects; ++t)
    {
        const juce::String name (td::effectName (t));
        const float mix = (t == 3 || t == 5) ? 0.5f : 1.0f;
        layout.add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "mix" + juce::String (t), 1 }, name + " Mix", 0.0f, 1.0f, mix),
                    std::make_unique<juce::AudioParameterBool> (juce::ParameterID { "on" + juce::String (t), 1 }, name + " On", true));
    }
    layout.add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "in", 1 }, "Input dB", -24.0f, 0.0f, 0.0f),
                std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "out", 1 }, "Output dB", -24.0f, 12.0f, 0.0f));
    return layout;
}

ToneDrawProcessor::ToneDrawProcessor()
    : AudioProcessor (BusesProperties().withInput ("Input", juce::AudioChannelSet::stereo(), true)
                                       .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      params (*this, nullptr, "PARAMS", makeLayout())
{
    for (int t = 0; t < td::numEffects; ++t)
    {
        mixP[(size_t) t] = params.getRawParameterValue ("mix" + juce::String (t));
        onP[(size_t) t] = params.getRawParameterValue ("on" + juce::String (t));
        drafts[(size_t) t] = td::defaultParams ((td::EffectType) t);
    }
    inP = params.getRawParameterValue ("in");
    outP = params.getRawParameterValue ("out");
}

void ToneDrawProcessor::prepareToPlay (double sr, int)
{
    engine.prepare (sr);
    setLatencySamples (engine.latency());
    inGain.reset (sr, 0.02);
    outGain.reset (sr, 0.02);
    for (auto& m : mixSmooth) m.reset (sr / 64.0, 0.03);
}

bool ToneDrawProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    const auto in = l.getMainInputChannelSet(), out = l.getMainOutputChannelSet();
    return in == out && (in == juce::AudioChannelSet::mono() || in == juce::AudioChannelSet::stereo());
}

template <typename T>
void ToneDrawProcessor::run (juce::AudioBuffer<T>& buffer, bool bypassed)
{
    juce::ScopedNoDenormals noDenormals;
    const int channels = buffer.getNumChannels(), total = buffer.getNumSamples();
    if (channels == 0) return;

    td::Transport t;
    if (auto* head = getPlayHead())
        if (auto pos = head->getPosition())
        {
            if (auto s = pos->getTimeInSamples()) { t.valid = true; t.samplePos = *s; }
            t.playing = pos->getIsPlaying() || pos->getIsRecording();
            if (auto b = pos->getBpm()) t.bpm = *b;
            if (auto ts = pos->getTimeSignature()) t.beatsPerBar = ts->numerator;
        }

    inGain.setTargetValue (juce::Decibels::decibelsToGain (inP->load()));
    outGain.setTargetValue (juce::Decibels::decibelsToGain (outP->load()));
    auto* l = buffer.getWritePointer (0);
    auto* r = channels > 1 ? buffer.getWritePointer (1) : nullptr;

    constexpr int chunk = 64;
    float left[chunk], right[chunk];
    for (int start = 0; start < total; start += chunk)
    {
        const int num = juce::jmin (chunk, total - start);
        td::EffectControls c;
        for (size_t e = 0; e < (size_t) td::numEffects; ++e)
        {
            mixSmooth[e].setTargetValue (mixP[e]->load());
            c.mix[e] = mixSmooth[e].getNextValue();
            c.on[e] = ! bypassed && onP[e]->load() > 0.5f;
        }
        for (int i = 0; i < num; ++i)
        {
            const float g = inGain.getNextValue();
            left[i] = (float) l[start + i] * g;
            right[i] = channels > 1 ? (float) r[start + i] * g : left[i];
        }
        auto part = t;
        part.samplePos += start;
        engine.process (left, right, num, part, c);
        for (int i = 0; i < num; ++i)
        {
            const float g = outGain.getNextValue();
            if (channels > 1) { l[start + i] = (T) (left[i] * g); r[start + i] = (T) (right[i] * g); }
            else              l[start + i] = (T) (0.5f * (left[i] + right[i]) * g);
        }
    }
}

void ToneDrawProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    auto state = params.copyState();
    state.removeChild (state.getChildWithName ("REGIONS"), nullptr);
    state.appendChild (td::StateManager::toTree (engine.regionManager().regions()), nullptr);
    if (auto xml = state.createXml()) copyXmlToBinary (*xml, dest);
}

void ToneDrawProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
    {
        auto state = juce::ValueTree::fromXml (*xml);
        if (! state.hasType (params.state.getType())) return;
        engine.regionManager().replaceAll (td::StateManager::fromTree (state.getChildWithName ("REGIONS")));
        params.replaceState (state);
    }
}

juce::AudioProcessorEditor* ToneDrawProcessor::createEditor() { return new ToneDrawEditor (*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new ToneDrawProcessor(); }
